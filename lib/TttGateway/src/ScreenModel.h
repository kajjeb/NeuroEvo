#pragma once
// Fills the screen's View from the gateway's state (hardware-free). The firmware adds
// the header's status line, the version and the speed text.
#include <stdio.h>
#include <string.h>

#include <RetroView.h>

#include "Gateway.h"

namespace tttgw {

inline void copyName(char* to, size_t size, const char* from) { snprintf(to, size, "%s", from); }

inline void fillView(const Gateway& gw, gwui::View& v) {
    v = gwui::View{};
    memset(&v, 0, sizeof v);   // padding too: Views are compared byte by byte
    bool on = gw.phase() != Phase::Idle;
    bool power = on && gw.powerMode();
    bool playoff = power && gw.inPlayoffs();
    v.screen = !on ? gwui::View::kLobby : playoff ? gwui::View::kPlayoff : power ? gwui::View::kPrelim : gwui::View::kDuel;

    const Lane& ln = gw.lane(0);   // with parallel matches the screen follows the first
    const gwui::Match& m = ln.match;
    v.lastMove = v.winLine = -1;
    if (on) {
        memcpy(v.board, m.board(), sizeof v.board);
        v.lastMove = int8_t(m.lastMove());
        v.winLine = int8_t(m.winLine());
        for (int s = 0; s < 2; s++) {
            copyName(v.fighter[s], sizeof v.fighter[s], gw.node(ln.seat[s]).name);
            v.mark[s] = m.markOf(s);
            v.score[s] = ln.matchPts[s];
        }
        v.game = ln.matchGames;
        v.games = ln.matchTarget;
    }

    // Standings: by points during a tournament, in the order they joined while waiting.
    int slot[gwui::kRows], n = 0;
    for (int i = 0; i < kMaxPlayers; i++)
        if (gw.node(i).used) slot[n++] = i;
    if (on)
        for (int x = 1; x < n; x++)
            for (int y = x; y > 0 && gw.node(slot[y]).points > gw.node(slot[y - 1]).points; y--) {
                int t = slot[y]; slot[y] = slot[y - 1]; slot[y - 1] = t;
            }
    for (int k = 0; k < n; k++) {
        const Node& node = gw.node(slot[k]);
        gwui::Row& r = v.rows[k];
        copyName(r.name, sizeof r.name, node.name);
        r.points = node.points;
        r.wins = node.wins;
        r.draws = node.draws;
        r.losses = node.losses;
        r.generation = uint16_t(node.last.generation > 65535 ? 65535 : node.last.generation);
        r.rank = node.rank;
        r.withdrawn = node.withdrawn;
        r.seat = !on ? -1 : slot[k] == ln.seat[0] ? 0 : slot[k] == ln.seat[1] ? 1 : -1;
    }
    v.nRows = uint8_t(n);

    if (!on) {
        snprintf(v.title, sizeof v.title, "STANDBY");
    } else if (!power) {
        snprintf(v.title, sizeof v.title, "DUEL");
    } else if (!playoff) {
        snprintf(v.title, sizeof v.title, "PRELIM ROUND %d/%d", gw.prelimRound(), gw.prelimRounds());
        if (gw.restingSlot() >= 0) copyName(v.resting, sizeof v.resting, gw.node(gw.restingSlot()).name);
    } else {
        const Bracket& b = gw.bracket();
        v.treeSize = uint8_t(b.size());
        v.live = uint8_t(b.node());
        snprintf(v.title, sizeof v.title, "%s", v.live == 1 || !v.live ? "FINAL" : v.live < 4 ? "SEMIFINAL" : "QUARTERFINAL");
        for (int k = 1; k < 2 * b.size() && k < gwui::kTree; k++) {
            int seed = b.at(k);
            if (seed < 0) continue;
            copyName(v.tree[k], sizeof v.tree[k], gw.node(gw.slotOfSeed(seed)).name);
            // Where this player enters: the start place, or one further on after a bye.
            if (k >= b.size()) v.seed[b.at(k ^ 1) >= 0 ? k : k / 2] = uint8_t(seed + 1);
        }
    }
}

}  // namespace tttgw
