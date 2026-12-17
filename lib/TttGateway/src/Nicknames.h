#pragma once
// Board nicknames (see "Board nicknames" in doc/hardware.md). The gateway shows
// a known board under its nickname instead of the player name the node reports
// (vegeta, goku, Node-xxxx), so the screen, the journal and the stadium site
// all use the same name. Boards are recognised by the last two MAC bytes, which
// is also the label printed on the board (1B88 = ...:1b:88).
// Unknown boards keep the name they send, so `name <name>` on a node still
// works for them.
#include <stdint.h>

#include <Radio.h>

namespace tttgw {

struct Nickname {
    uint8_t hi, lo;      // last two MAC bytes = the board label
    const char* name;    // at most 11 letters (the protocol name field holds 12)
};

static const Nickname kNicknames[] = {
    {0x1B, 0x88, "Ibby"},    // label 1B88
    {0x10, 0x24, "Loza"},    // label 1024
    {0xE1, 0x70, "Eseven"},  // label E170, the Cardputer
    {0x14, 0x34, "Laea"},    // label 1434
    {0x63, 0x74, "Geta"},    // label 6374
    {0xC2, 0xE8, "Czeb"},    // label C2E8
    {0x63, 0x24, "Geza"},    // label 6324
};

// The nickname for this board, or nullptr when the board is not in the table.
inline const char* nicknameFor(const tttlink::Mac& mac) {
    for (const Nickname& n : kNicknames)
        if (mac.b[4] == n.hi && mac.b[5] == n.lo) return n.name;
    return nullptr;
}

}  // namespace tttgw
