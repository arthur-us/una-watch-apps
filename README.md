# UNA Watch apps

Two sport apps for the [UNA Watch](https://github.com/UNAWatch/una-sdk) (240×240 round MIP, 64 colours, 4 buttons).
Both run in the SDK's LVGL simulator and build for the watch. **Neither has been tested on a physical watch yet.**

## Padel
Match score on a top-down court, golden point or advantage, tie-break, server side, heart-rate zone pill,
animated alerts (golden point, game won, change sides), match statistics and FIT recording.

![Padel](apps/Padel/Docs/screens.png)

## Climb
Bouldering logbook: Font or V grades, attempt timer, free or timed rest, session pyramid, history and FIT recording.
A stick climber tops out when you send and drops on the pad when you fall.

![Climb](apps/Climb/Docs/screens.png)

## Build and play (macOS)
1. `brew install cmake ninja sdl2`
2. Clone the SDK with its submodules into `una-sdk/` (developed against `1b8994f8`):
   `git clone --recurse-submodules https://github.com/UNAWatch/una-sdk.git`
3. For watch builds, put the Arm GNU Toolchain 14.3 in `tools/` and the SDK's Python dependencies in `tools/venv`.
4. Run `apps/Padel/play.sh` or `apps/Climb/play.sh`. Keys 1–4 are the watch buttons L1, L2, R1, R2.
