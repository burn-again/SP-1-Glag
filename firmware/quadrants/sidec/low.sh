cd @HERE@; N=$PWD/fw/living_lfo/tuner; mkdir -p n
gcc -std=gnu99 -O2 -fno-math-errno -ffp-contract=off -fPIE -ffunction-sections -fdata-sections -w -DOUT_GAIN=0.18f -DQD_TUNE -DGL_HOST_TUNE -I. -I$N -I$N/../.. -I$N/../../quadrants "-DDATA=\"d/${1}_$2.h\"" "-DLQ=\"$N/lq.c\"" "-DWAVE_TO=\"n/$1.$2\"" -Wl,--gc-sections -o n/$1.$2.x host.c ho/N.*.o -lm && ./n/$1.$2.x
