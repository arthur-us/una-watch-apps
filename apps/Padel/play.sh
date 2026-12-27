#!/bin/sh
# Play in the simulator. Keys: 1 = their point (L1), 2 = our point (L2), 3 = menu (R1), 4 = undo (R2).
cd "$(dirname "$0")" && . ../../env.sh
S=Software/Apps/LVGL-GUI/simulator
[ -f $S/build/build.ninja ] || cmake -G Ninja -S $S -B $S/build -DCMAKE_BUILD_TYPE=Debug
cmake --build $S/build && cd $S/build/bin && UNA_SIM_LOOK=watch exec ./PadelSimulator
