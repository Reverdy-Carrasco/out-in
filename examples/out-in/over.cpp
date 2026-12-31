// out-in: a take from OUT-IN replaces what its track held, and the track plays on meanwhile.
//
// The firmware adds a recording to what the track holds, in the very memory the track is played from. For a take from
// OUT-IN, which is a copy of what is heard, that doubles the track; and as soon as the playing head leaves the
// recording one, it plays the take instead of the track.
//
// Here such a take goes beside the track, as if onto a track of its own. The audio thread puts the frames, each with
// its place on the tape, into a long queue. The tape's own service, which loads and saves the tape in the background,
// takes them from there and writes them over the track on the storage. While the take runs, the service goes on loading
// that track as it was before the take: the firmware keeps the old sound anyway, for its undo. When the take ends the
// last frames are written, and the track is loaded again: it plays the take from then on. One undo brings the old
// sound back, as for any recording.
//
// A take belongs to the tape it started on. When another tape is loaded before all of it is written, the rest is
// dropped: nothing of it goes onto the tape just loaded.
//
// Where a take begins or ends in the middle of a sound, 128 frames (3 ms) go from the one to the other. On silence the
// first and the last frame stand as they are.

#include "over.h"

typedef unsigned short u16;

enum { QUEUE = 1 << 17, RUNS = 1 << 12 };                   // frames (3 s), and unbroken stretches of them
enum { CHUNK_BITS = 14, CHUNK = 1 << CHUNK_BITS, CHUNK_BYTES = CHUNK * 8, CHUNKS = 969 };
enum { DONE = 4, TICK_BITS = 9 };
enum { FADE_BITS = 7, FADE = 1 << FADE_BITS };

struct Frame { i32 left, right; };
struct Run { u32 at; i32 place; u32 take; i32 track, tape; };   // from queue position `at`, tape frame `place` and on
struct Room {                                               // the pack's working memory
    Frame work[CHUNK];                                      // the piece of the tape being written
    Frame queue[QUEUE];
    Run runs[RUNS];
    u16 before[CHUNKS + 1];                                 // where the track's pieces stood before the take
    OverDone done[DONE];                                    // takes written, for levels.cpp; the last one under way
    u32 levels[LEVELS_ROOM / 4];
};
typedef char room_is_what_the_recipe_asks[sizeof(Room) <= 1394688 ? 1 : -1];

#define TRACK         (*(const volatile i32*)0x11905a08u)
#define LOOP_IN       (*(const volatile i32*)0x84c62220u)   // frames
#define LOOP_OUT      (*(const volatile i32*)0x84c62224u)

typedef i32 (*TapeFn)(u32 track, u32 offset, u32 bytes, void* buffer);
typedef i32 (*MapFn)(i32 track, i32 chunk);
typedef void (*StaleFn)(i32 from, i32 to);
typedef void (*EdgesFn)(i32 from, i32 to, i32 in, i32 out, u32 tracks);
#define TAPE_READ     ((TapeFn)0x8fc21bacu)
#define TAPE_WRITE    ((TapeFn)0x8fc21d1cu)
#define MAP_GET       ((MapFn)0x8fc225bcu)
#define CHUNKS_STALE  ((StaleFn)0x8fc218f8u)
#define EDGES_STALE   ((EdgesFn)0x8fc2337cu)

extern "C" {
volatile i32 op1f_oi_over;                                  // the take under way goes to the queue
volatile i32 op1f_oi_before_track = -1;                     // the track loaded as it was before the take, or none
u16* op1f_oi_before;
i32 op1f_oi_slot[8] = { 1, 0, 0, 0, 0, 0, 0, 0 };           // what the recording stage takes for a piece in memory
}

static Room* volatile room;

// The audio thread's.
static volatile u32 put, runs_put, take;
static i32 next_place, track, tape;                         // tape: the one the take started on
static volatile u32 lost;

// The tape service's.
static volatile u32 got, run_got;                           // run_got: runs begun
static bool open;                                           // a take is being written
static u32 open_take, frames_in;
static i32 open_track, open_tape, chunk = -1, low, high;
static bool changed, fades_in, fades_out, notes;
static volatile u32 failed;

static volatile u32 done_put, done_got;                     // takes written, and seen to by the frame function

void over_room(void* memory) {
    levels_room(((Room*)memory)->levels);
    room = (Room*)memory;
}

const OverDone* over_done() { return done_got != done_put ? &room->done[done_got & (DONE - 1)] : 0; }
void over_done_with() { done_got = done_got + 1; }

u32 over_lost() { return lost; }
u32 over_failed() { return failed; }

void over_begin() {
    track = TRACK;
    if (room == 0 || (u32)track >= 4) return;
    tape = TAPE;
    take = take + 1;
    next_place = -1;
    op1f_oi_over = 1;
}

void over_end() { op1f_oi_over = 0; }

void over_block() {
    if (op1f_oi_over == 0 || TRACK == track) return;
    if ((u32)TRACK >= 4) return;
    track = TRACK;                                          // another track: another take
    take = take + 1;
    next_place = -1;
}

// One frame of the take and its place, from the recording stage's loop.
extern "C" void op1f_oi_keep(i32 left, i32 right, i32 place) {
    Room* const r = room;
    const u32 at = put;
    if (at - got >= QUEUE) {
        lost = lost + 1;
        next_place = -1;
        return;
    }
    if (place != next_place) {
        const u32 n = runs_put;
        if (n - run_got >= RUNS - 1) {
            lost = lost + 1;
            next_place = -1;
            return;
        }
        Run& run = r->runs[n & (RUNS - 1)];
        run.at = at;
        run.place = place;
        run.take = take;
        run.track = track;
        run.tape = tape;
        runs_put = n + 1;
    }
    next_place = place + 1;
    Frame& f = r->queue[at & (QUEUE - 1)];
    f.left = left;
    f.right = right;
    put = at + 1;
}

static void save_work(Room* r) {
    if (changed && TAPE_WRITE(open_track, (u32)chunk * CHUNK_BYTES, CHUNK_BYTES, r->work) < 0) failed = failed + 1;
    changed = false;
}

// The piece as it stands on the storage now, what this take has already written of it included.
static void load_work(Room* r, i32 which) {
    save_work(r);
    chunk = which;
    const i32 before = op1f_oi_before_track;
    op1f_oi_before_track = -1;
    if (TAPE_READ(open_track, (u32)which * CHUNK_BYTES, CHUNK_BYTES, r->work) < 0) failed = failed + 1;
    op1f_oi_before_track = before;
}

static u32 map_sum(i32 of) {
    static u16 pieces[CHUNKS];
    for (i32 k = 0; k < CHUNKS; k++) pieces[k] = (u16)MAP_GET(of, k);
    return levels_sum(pieces);
}

static void open_take_of(Room* r, const Run& run) {
    open = true;
    open_take = run.take;
    open_track = run.track;
    open_tape = run.tape;
    frames_in = 0;
    fades_in = fades_out = changed = false;
    chunk = -1;
    low = 0x7fffffff;
    high = 0;
    for (i32 k = 0; k < CHUNKS; k++) r->before[k] = (u16)MAP_GET(open_track, k);
    op1f_oi_before = r->before;
    notes = done_put - done_got < DONE;                     // else four takes wait already: this one's levels stay
    if (notes) {
        OverDone& done = r->done[done_put & (DONE - 1)];
        done.tape = open_tape;
        done.track = open_track;
        done.before = levels_sum(r->before);
        for (u32 k = 0; k < OVER_TICKS / 32; k++) done.ticks[k] = 0;
    }
    op1f_oi_before_track = open_track;
}

static void close_take(Room* r) {
    save_work(r);
    op1f_oi_before_track = -1;
    if (high > low) {
        CHUNKS_STALE(low, high);
        EDGES_STALE(low, high, LOOP_IN, LOOP_OUT, 1u << open_track);
        if (notes) {
            r->done[done_put & (DONE - 1)].after = map_sum(open_track);
            done_put = done_put + 1;
        }
    }
    open = false;
}

// Another tape stands in the unit: what is not written yet has no place there. The firmware has emptied its memory of
// the tape at the load, so nothing is stale.
static void drop_take() {
    op1f_oi_before_track = -1;
    changed = false;
    chunk = -1;
    open = false;
}

static bool sounds(const Room* r, i32 from) {
    for (i32 k = from; k < CHUNK && k < from + FADE; k++)
        if (r->work[k].left != 0 || r->work[k].right != 0) return true;
    return false;
}

static i32 between(i32 old, i32 now, i32 part) {
    return (old >> FADE_BITS) * (FADE - part) + (now >> FADE_BITS) * part;
}

// Called by the tape's service with the tape's lock held and a tape open. While the take runs, one piece a call, like
// the service's own work; all there is when the take has ended or the firmware wants everything written.
extern "C" void op1f_oi_serve(i32 all) {
    Room* const r = room;
    if (r == 0) return;
    const i32 here = TAPE;                                  // no load begins or ends while the lock is held
    if (open && open_tape != here) drop_take();
    for (bool loaded = false;;) {
        const bool runs = op1f_oi_over != 0;                // read in this order: the audio thread writes in the other
        const u32 latest = take;
        const u32 end = put;
        const u32 runs_end = runs_put;
        const u32 at = got;
        if (at == end) {
            if (open && (!runs || latest != open_take)) close_take(r);
            return;
        }
        u32 n = run_got;
        while (n != runs_end && r->runs[n & (RUNS - 1)].at == at) n++;
        run_got = n;
        const Run run = r->runs[(n - 1) & (RUNS - 1)];
        u32 stop = n != runs_end ? r->runs[n & (RUNS - 1)].at : end;
        if (open && run.take != open_take) close_take(r);
        if (run.tape != here) {
            got = stop;
            continue;
        }
        if (!open) open_take_of(r, run);

        const bool ended = !runs || latest != run.take;
        u32 last = end;                                     // the end of the take, once it is known
        if (ended) {
            for (u32 k = n; k != runs_end; k++)
                if (r->runs[k & (RUNS - 1)].take != run.take) { last = r->runs[k & (RUNS - 1)].at; break; }
        } else {                                            // the last frames wait: they may be the take's last
            if (end - at <= FADE) {
                if (all) { save_work(r); }
                return;
            }
            if (end - FADE - at < stop - at) stop = end - FADE;
        }

        const i32 place = run.place + (i32)(at - run.at);
        const i32 which = place >> CHUNK_BITS;
        if ((u32)which >= CHUNKS) {                         // past the tape's end
            got = stop;
            continue;
        }
        if (which != chunk) {
            if (loaded && !all && !ended) return;
            load_work(r, which);
            loaded = true;
        }
        const i32 from = place & (CHUNK - 1);
        i32 count = (i32)(stop - at);
        if (count > CHUNK - from) count = CHUNK - from;
        if (ended && last - at > FADE && last - at - FADE < (u32)count) count = (i32)(last - at - FADE);
        if (frames_in == 0) fades_in = sounds(r, from);
        const bool closing = ended && last - at <= FADE;
        if (closing && !fades_out) fades_out = sounds(r, from);

        Frame* to = r->work + from;
        for (i32 k = 0; k < count; k++, to++) {
            Frame f = r->queue[(at + k) & (QUEUE - 1)];
            i32 part = FADE;
            if (fades_in && frames_in < FADE) part = (i32)frames_in;
            if (closing && fades_out && (i32)(last - at) - k - 1 < part) part = (i32)(last - at) - k - 1;
            if (part < FADE) {
                f.left = between(to->left, f.left, part);
                f.right = between(to->right, f.right, part);
            }
            *to = f;
            if (frames_in < FADE) frames_in++;
        }
        changed = true;
        if (notes && count > 0)
            for (i32 k = place >> TICK_BITS; k <= (place + count - 1) >> TICK_BITS; k++)
                r->done[done_put & (DONE - 1)].ticks[k >> 5] |= 1u << (k & 31);
        if (place < low) low = place;
        if (place + count > high) high = place + count;
        got = at + count;
    }
}
