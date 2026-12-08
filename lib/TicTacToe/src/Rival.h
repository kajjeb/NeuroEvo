#pragma once
// Rival model: what a real opponent was seen to play, position by position.
// A node fills it from its tournament games (step 1e) and the fitness then
// scores networks against it (ttt::rivalScore), so the node learns to punish
// the mistakes its rival really makes. Hardware-free, fixed size, no allocation.
#include <stdint.h>
#include <string.h>

namespace ttt {

struct Rival {
    // Positions remembered. In the PC simulation two trained nodes met about
    // 100 different rival positions in 900 games, so 128 keeps them all with
    // room to spare; 128 x 11 bytes = about 1.4 KB.
    static constexpr int kSlots = 128;
    // When one position has been seen more than this many times, its counts
    // are halved: old games fade and the model follows a rival that changes.
    static constexpr int kFadeAbove = 12;

    struct Slot {
        uint16_t code;       // boardCode() of the position the rival faced
        uint8_t count[9];    // times the rival chose each cell there
        int total() const {
            int t = 0;
            for (int i = 0; i < 9; i++) t += count[i];
            return t;
        }
    };

    Slot slot[kSlots];
    uint16_t used;           // slots filled, from the start of slot[]

    void clear() { memset(this, 0, sizeof *this); }

    const Slot* find(int code) const {
        for (int i = 0; i < used; i++)
            if (slot[i].code == code) return &slot[i];
        return nullptr;
    }

    // The rival chose `cell` in the position with this code.
    void add(int code, int cell) {
        Slot* s = const_cast<Slot*>(find(code));
        if (!s) s = freeSlot(code);
        s->count[cell]++;
        if (s->total() > kFadeAbove)
            for (int i = 0; i < 9; i++) s->count[i] /= 2;
    }

private:
    // A new slot; when all are taken, the least-seen position makes room.
    Slot* freeSlot(int code) {
        Slot* s;
        if (used < kSlots) {
            s = &slot[used++];
        } else {
            s = &slot[0];
            for (int i = 1; i < kSlots; i++)
                if (slot[i].total() < s->total()) s = &slot[i];
        }
        memset(s, 0, sizeof *s);
        s->code = uint16_t(code);
        return s;
    }
};

}  // namespace ttt
