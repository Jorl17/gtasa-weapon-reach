#!/bin/sh
# Prints, for each change of gun, the depth of the gun inside his body in cm. "r58:4" is 4 cm while the hand returns at 58 %.
cd "$(dirname "$0")"
export OPENBLAS_NUM_THREADS=1
for a in idle_armed run_armed run_player sprint_civi; do
  for g in ak47 m4 mp5lng chromegun colt45 "chromegun --holding ak47" "colt45 --holding mp5lng" "colt45 --two colt45" "tec9 --two tec9" "sawnoff --two sawnoff" "colt45 --holding tec9 --two colt45,tec9" "tec9 --holding ak47 --two tec9"; do echo "$g --anim $a"; done
done | xargs -P 6 -I{} sh -c "python viewer.py '$1' x {} --depth" | sort
