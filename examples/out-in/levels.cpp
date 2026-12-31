// out-in: a take holds the levels tape automation played its track with, so the track's level goes back to 100 over it.
//
// Tape automation keeps marks along each track: from here on go to this level, and take this long. When a take from
// OUT-IN has replaced a stretch of a track, that stretch gets level 100, and the marks around it are set so that the
// track plays before and after the stretch as it did. A change under way at its end goes on in up to nine pieces along
// the same line.
//
// The unit's undo knows nothing of the marks. We keep those from before the last takes and give them back when the take
// is undone, and take them again when it is redone, unless they were changed since.
//
// Each take is kept together with its tape, and used only while that tape is the one loaded. The unit forgets its undo at
// a load, but the base can keep it for a pack (scratch tape: to the draft and back), so a load does not forget the takes.
// A step of the undo is a take's only when it goes between the very pieces its track held before the take and with it.
//
// All here runs on the display thread, once a frame. It needs tape automation 16 or later; without it nothing is done.

#include "build_r6e_card.h"
#include "over.h"
#include "tape_automation.h"

typedef unsigned short u16;
typedef Op1fTapeAutoMark Mark;

enum { TICK_BITS = 9, TICK = 1 << TICK_BITS };              // a mark stands on a multiple of 512 frames
enum { MARKS = 128, TRACK_ALONE = 100 };                    // the most a tape holds; the track as recorded
enum { PAST = 16, CHUNKS = 969 };

#define SNAPSHOT      (*(const volatile i32*)0x848cff90u)   // the unit's undo: the record in use, 0 to 7
#define MAP_OF(record, track) ((const volatile u16*)(0x84c68d88u + (u32)(record) * 22160u + (u32)(track) * 1938u))

struct List { u32 count; Mark marks[MARKS]; };
struct Take {                                               // one take's marks, before and with it
    u32 before, after;                                      // what its track held then, as a sum of the pieces' places
    i32 tape, track;
    bool used, undone, applied;                             // applied: the marks stand as `undone` says
    List old, now;
};
struct Room { Take takes[PAST]; List list, made; };
typedef char room_is_what_is_given[sizeof(Room) <= LEVELS_ROOM ? 1 : -1];

static Room* room;
static u32 newest;                                          // the last take's place among `takes`
static i32 record = -1;
static i32 tape = -1;                                       // the one `record` is of

void levels_room(void* memory) { room = (Room*)memory; }

static void copy_mark(Mark& to, const Mark& from) {
    to.at = from.at;
    to.fade = from.fade;
    to.from8 = from.from8;
    to.track = from.track;
    to.level = from.level;
    to.step = from.step;
}

static void copy_list(List& to, const List& from) {
    to.count = from.count;
    for (u32 k = 0; k < from.count; k++) copy_mark(to.marks[k], from.marks[k]);
}

static bool same(const List& a, const List& b) {
    if (a.count != b.count) return false;
    for (u32 k = 0; k < a.count; k++)
        if (a.marks[k].at != b.marks[k].at || a.marks[k].level != b.marks[k].level || a.marks[k].step != b.marks[k].step) return false;
    return true;
}

static void read(i32 track, List& list) {
    const u32 count = op1f_tape_auto_marks((u32)track, list.marks, MARKS);
    list.count = count < MARKS ? count : (u32)MARKS;
}

static u32 divided(u32 n, u32 by) {
    u32 q = 0, r = 0;
    for (i32 bit = 31; bit >= 0; bit--) {
        r = (r << 1) | ((n >> bit) & 1u);
        if (r >= by) {
            r -= by;
            q |= 1u << bit;
        }
    }
    return q;
}

// The level a mark gives at a frame at or after its place.
static u32 level_at(const Mark& mark, u32 frame) {
    const u32 to = mark.level * 256u, from = mark.from8;
    u32 done = frame - mark.at, fade = mark.fade;
    if (done >= fade) return (to + 128) >> 8;
    while (fade > 0xffffu) { fade >>= 1; done >>= 1; }
    const u32 now = to >= from ? from + divided((to - from) * done, fade) : from - divided((from - to) * done, fade);
    return (now + 128) >> 8;
}

static void put(List& list, u32 tick, u32 level, u32 step) {
    if (list.count >= MARKS) {
        list.count = MARKS + 1;                             // too many: seen by the caller
        return;
    }
    Mark& mark = list.marks[list.count++];
    mark.at = tick << TICK_BITS;
    mark.fade = TICK;
    mark.from8 = 0;
    mark.track = 0;
    mark.level = (unsigned char)level;
    mark.step = (unsigned char)step;
}

// `from` with level 100 over the ticks first to last, both touched by the take. A cut takes one tick: the first ends
// where the take begins, so that its first sound is whole. False when there are too many marks.
static bool flat(const List& from, u32 first, u32 last, bool in_pieces, List& to) {
    to.count = 0;
    const u32 start = first ? first - 1 : 0;
    if (last < start + 2) {                                 // under 35 ms: left as it is
        copy_list(to, from);
        return true;
    }
    u32 k = 0;
    while (k < from.count && (from.marks[k].at >> TICK_BITS) < start) copy_mark(to.marks[to.count++], from.marks[k++]);
    if (k) {
        const Mark& mark = from.marks[k - 1];
        if (mark.level != TRACK_ALONE || mark.at + mark.fade > (start << TICK_BITS)) put(to, start, TRACK_ALONE, 0);
    }
    while (k < from.count && (from.marks[k].at >> TICK_BITS) <= last) k++;
    if (k) {
        const Mark& mark = from.marks[k - 1];               // the one that counts at the take's end
        const u32 at = last << TICK_BITS, end = mark.at + mark.fade;
        if (mark.at == at) {
            const u32 level = (mark.from8 + 128u) >> 8;
            if (level != TRACK_ALONE) put(to, last - 1, level, 0);
            put(to, last, mark.level, mark.step);
        } else if (end <= at || mark.step == 0 || !in_pieces) {
            if (mark.level != TRACK_ALONE) put(to, last, mark.level, 0);
        } else {
            const u32 quarter = mark.fade >> (mark.step - 1);   // of a beat
            const u32 next = k < from.count ? from.marks[k].at : 0xffffffffu;
            u32 here = last;
            const u32 level = level_at(mark, at);
            if (level != TRACK_ALONE) put(to, here++, level, 0);
            bool any = false;
            for (i32 step = 9; step > 0; step--) {
                const u32 length = quarter << (step - 1), now = here << TICK_BITS;
                if (length < TICK || now + length > end) continue;
                if (now >= next) break;
                put(to, here, level_at(mark, now + length), (u32)step);
                here = (now + length + TICK / 2) >> TICK_BITS;
                any = true;
            }
            if (next < end) {                               // the track's next mark starts from where the line was
                if ((here << TICK_BITS) < next) put(to, (next >> TICK_BITS) - 1 > here ? (next >> TICK_BITS) - 1 : here, level_at(mark, next), 0);
            } else if (to.count <= MARKS) {
                if (any) to.marks[to.count - 1].level = mark.level;
                else put(to, here, mark.level, 0);
            }
        }
    }
    for (; k < from.count; k++) put(to, from.marks[k].at >> TICK_BITS, from.marks[k].level, from.marks[k].step);
    return to.count <= MARKS;
}

u32 levels_sum(const volatile u16* pieces) {
    u32 sum = 2166136261u;
    for (u32 k = 0; k < CHUNKS; k++) sum = (sum ^ pieces[k]) * 16777619u;
    return sum;
}

// The stretches of a take, one after the other. 1: done. 0: not now.
static i32 level_out(const OverDone& done) {
    Take* take = 0;
    read(done.track, room->list);
    if (room->list.count == 0) return 1;
    copy_list(room->made, room->list);
    for (i32 pieces = 1; pieces >= 0; pieces--) {
        List &list = room->made, &spare = room->takes[(newest + 1) & (PAST - 1)].now;
        copy_list(list, room->list);
        take = &room->takes[(newest + 1) & (PAST - 1)];
        take->used = false;
        bool fits = true;
        for (u32 k = 0; fits && k < OVER_TICKS;) {
            if (!((done.ticks[k >> 5] >> (k & 31)) & 1u)) { k++; continue; }
            const u32 first = k;
            while (k < OVER_TICKS && ((done.ticks[k >> 5] >> (k & 31)) & 1u)) k++;
            fits = flat(list, first, k - 1, pieces != 0, spare);
            if (!fits) break;
            copy_list(list, spare);
        }
        if (!fits) continue;
        if (same(list, room->list)) return 1;
        const i32 answer = op1f_tape_auto_set((u32)done.track, list.marks, list.count);
        if (answer == 0) return 0;
        if (answer < 0) continue;
        read(done.track, take->now);
        copy_list(take->old, room->list);
        take->before = done.before;
        take->after = done.after;
        take->tape = done.tape;
        take->track = done.track;
        take->undone = false;
        take->applied = take->used = true;
        newest = newest + 1;
        op1f_log(3, "out-in", 2, "out-in: track %u's level is 100 over the take: %u marks, %u before", (u32)done.track + 1, take->now.count, take->old.count);
        return 1;
    }
    op1f_log(2, "out-in", 3, "out-in: no room for the marks that set track %u's level to 100 over the take", (u32)done.track + 1);
    return 1;
}

// One step of the unit's undo or redo: which take went or came back?
static void follow_undo(i32 loaded) {
    const i32 now = SNAPSHOT, was = record;
    record = now;
    if (was < 0 || (now != was - 1 && now != was + 1)) return;
    for (u32 k = 0; k < PAST; k++) {
        Take& take = room->takes[(newest - k) & (PAST - 1)];
        if (!take.used || take.tape != loaded) continue;
        const u32 here = levels_sum(MAP_OF(now, take.track)), there = levels_sum(MAP_OF(was, take.track));
        if (here == there) continue;
        if (now < was && !take.undone && there == take.after && here == take.before) {
            take.undone = true;
        } else if (now > was && take.undone && there == take.before && here == take.after) {
            take.undone = false;
        } else {
            continue;
        }
        take.applied = !take.applied;
        return;
    }
}

// The marks that go with an undo or a redo, the takes in the order they went or came. Tape automation says "not now"
// as long as the tape key is held, which it is for an undo.
static void give_back(i32 loaded) {
    for (i32 redo = 0; redo < 2; redo++) {
        for (u32 k = 0; k < PAST; k++) {
            Take& take = room->takes[(redo ? newest + 1 + k : newest - k) & (PAST - 1)];
            if (!take.used || take.tape != loaded || take.applied || take.undone == (redo != 0)) continue;
            const List &want = take.undone ? take.old : take.now, &stands = take.undone ? take.now : take.old;
            read(take.track, room->list);
            if (!same(room->list, stands)) {                // changed since: left as they are
                take.used = false;
                continue;
            }
            const i32 answer = op1f_tape_auto_set((u32)take.track, want.marks, want.count);
            if (answer == 0) return;
            if (answer < 0) take.used = false;
            take.applied = true;
        }
    }
}

void levels_frame() {
    if (room == 0 || &op1f_tape_auto_set == 0 || &op1f_tape_auto_marks == 0) {
        while (over_done() != 0) over_done_with();
        return;
    }
    const i32 here = TAPE;
    if (here != tape) {
        tape = here;
        record = SNAPSHOT;
    }
    if (here < 0) return;                                   // a tape is being loaded
    const OverDone* const done = over_done();
    if (done != 0) {
        if (done->tape != here) {
            over_done_with();
            return;
        }
        record = SNAPSHOT;
        if (level_out(*done)) over_done_with();
        return;
    }
    if (SNAPSHOT != record) follow_undo(here);
    give_back(here);
}
