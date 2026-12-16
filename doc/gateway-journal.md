# Gateway journal: interviews and moods (step 1f)

What the gateway writes into each tournament file after the games, and how the stadium site shows it. Code: `lib/Journal/` (hardware-free, tests in `test/test_journal`). Terms are in [glossary.md](glossary.md) under "Journal and interview".

## Idea
No node sends a report. The gateway refereed every game, so it already knows the facts. It writes the winner's post-match interview from them: a facts line built from the real numbers, plus an opener and a closer picked from sentences written in advance. No AI service, no new radio message (protocol stays at version 1).

## Mood
- One score per player, -100 (gloomy) to +100 (cocky), kept in RAM (a reboot starts again).
- After each finished tournament: old mood halved (the fade), plus a push from the win margin and from the streak.
- Margin push = (wins - losses) as a percentage of decisive games (draws left out) times 6, capped at +-40. Draws were left out in 1.7.11 after the first live tournament (209 wins, 594 draws, 197 losses) gave a mood of only +2.
- Streak push: +10 per extra tournament won in a row, up to +30.
- Words: boastful at 15 or more, humble at -5 or less, calm between. The site uses the same limits for the mood tag.

## Sentence pools (gateway 1.7.12)
Per mood, 8 openers and 8 closers, in English and French, in geek-lore voices. A few are short well-known one-liners used as homage, approved by the owner. The tournament number and the facts pick which ones are used, so two tournaments rarely read the same.

## Where it goes
| Gateway version | What it added |
| --- | --- |
| 1.7.9 | `reports[].streak` and the winner's `text` (EN, FR). |
| 1.7.10 | `reports[].mood` and the mood model. |
| 1.7.11 | Margin on decisive games, thresholds 15 and -5. |
| 1.7.12 | Pools of 8 openers and 8 closers per mood. |

Fields are listed in the stadium repo's [doc/data-format.md](https://github.com/kajjeb/Tic-tac-toe-stadium/blob/main/doc/data-format.md). On the site, newspaper-style boxes read `data/journal.json` on their own timer, apart from the 3D replay; the mood word sits in each box's kicker line.

## Not done
- A mood that moves during a tournament (needs nodes to send signals).
- Node-side facts (favourite move, `vary`) in the report.
- Retro display and sound for the interview (waiting for hardware).
