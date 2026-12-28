#!/bin/sh
# Play in the simulator. Keys: 1 = L1 (up), 2 = L2 (down), 3 = R1 (select, stop), 4 = R2 (back, fail).
cd "$(dirname "$0")" && . ../../env.sh
S=Software/Apps/LVGL-GUI/simulator
[ -f $S/build/build.ninja ] || cmake -G Ninja -S $S -B $S/build -DCMAKE_BUILD_TYPE=Debug
cmake --build $S/build && cd $S/build/bin && UNA_SIM_LOOK=watch exec ./ClimbSimulator
