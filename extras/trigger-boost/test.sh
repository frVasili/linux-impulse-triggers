#!/usr/bin/env bash
# No hardware: a stub libSDL2 records what it receives. The caller is a plugin loaded with dlopen()
# and linked like Wine's winebus.so (-Bsymbolic, dlsym through the PLT).
set -euo pipefail
cd "$(dirname "$0")"
rm -rf testbuild; mkdir testbuild
cat > testbuild/stub.c <<'C'
#include <stdio.h>
#include <stdint.h>
int SDL_JoystickRumble(void *j, uint16_t a, uint16_t b, uint32_t ms){printf("grip %u %u %u\n",a,b,ms);return j?7:-1;}
int SDL_JoystickRumbleTriggers(void *j, uint16_t a, uint16_t b, uint32_t ms){printf("trig %u %u %u\n",a,b,ms);return j?5:-1;}
C
cat > testbuild/bus.c <<'C'
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
typedef int (*fn)(void *, uint16_t, uint16_t, uint32_t);
const char *who(void){return "plugin";}
int bus(int n, char **v){
    void *h=dlopen("libSDL2-2.0.so.0",RTLD_NOW); if(!h){puts(dlerror());return 1;}
    fn grip=(fn)dlsym(h,"SDL_JoystickRumble"), trig=(fn)dlsym(h,"SDL_JoystickRumbleTriggers");
    if(dlsym(h,"SDL_Nope")||!dlerror())return 2;
    for(int i=1;i+1<n;i+=2){int a=atoi(v[i]),b=atoi(v[i+1]);
        if(grip(h,a,b,1000)!=7||trig(h,a,b,1000)!=5)return 3;}
    return 0;}
C
cat > testbuild/main.c <<'C'
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
int main(int n,char**v){
    /* RTLD_NEXT from the main program must resolve as it does without this library. */
    size_t (*len)(const char*)=(size_t(*)(const char*))dlsym(RTLD_NEXT,"strlen");
    if(!len||len("four")!=4)return 9;
    void*p=dlopen("./testbuild/bus.so",RTLD_NOW); if(!p){puts(dlerror());return 8;}
    return ((int(*)(int,char**))dlsym(p,"bus"))(n,v);}
C
cc -shared -fPIC -Wl,-soname,libSDL2-2.0.so.0 testbuild/stub.c -o testbuild/libSDL2-2.0.so.0
cc -shared -fPIC -Wl,-Bsymbolic testbuild/bus.c -o testbuild/bus.so
cc testbuild/main.c -o testbuild/main
export LD_LIBRARY_PATH=$PWD/testbuild
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
make -s shim OUT="$T" REAL="$PWD/testbuild/libSDL2-2.0.so.0"
pass=0
OVERLAY=
run(){ env LD_LIBRARY_PATH="$T:$LD_LIBRARY_PATH" LD_PRELOAD="$OVERLAY" "$@" 2>/dev/null; }
check(){ if [ "$2" = "$3" ]; then pass=$((pass+1)); else printf 'FAIL %s\nwant:\n%s\ngot:\n%s\n' "$1" "$2" "$3"; exit 1; fi; }
trig(){ grep '^trig' | cut -d' ' -f2,3 | tr '\n' ' '; }
V="0 0 1 0 0 655 6553 13107 32767 32768 40000 65535"
suite(){
  check "without the booster" "0 0 1 0 0 655 6553 13107 32767 32768 40000 65535 " "$(./testbuild/main $V | trig)"
  check "default is pass-through" "$(./testbuild/main $V)" "$(run ./testbuild/main $V)"
  check "gain 2, zero kept, clamp" "0 0 2 0 0 1310 13106 26214 65534 65535 65535 65535 " "$(run G7_TRIGGER_GAIN=2 ./testbuild/main $V | trig)"
  check "grips and duration unchanged" "$(./testbuild/main $V | grep grip)" "$(run G7_TRIGGER_GAIN=2 ./testbuild/main $V | grep grip)"
  check "duration passed on" "6" "$(run G7_TRIGGER_GAIN=2 ./testbuild/main $V | grep -c '^trig .* 1000$')"
  check "gain 1 is pass-through" "$(./testbuild/main $V)" "$(run G7_TRIGGER_GAIN=1 ./testbuild/main $V)"
  check "gain 3.5" "0 0 3500 35000 " "$(run G7_TRIGGER_GAIN=3.5 ./testbuild/main 0 0 1000 10000 | trig)"
  for bad in abc 0 -3 21 nan inf 2x 1,5; do check "bad gain $bad -> 1" "100 0 " "$(run G7_TRIGGER_GAIN=$bad ./testbuild/main 100 0 | trig)"; done
  run G7_TRIGGER_GAIN=2 G7_TRIGGER_LOG="$T/log" ./testbuild/main 0 0 6554 0 6554 0 0 40000 0 0 >/dev/null
  check "log: header plus changes only" "0.0 0.0 -> 0.0 0.0|10.0 0.0 -> 20.0 0.0|0.0 61.0 -> 0.0 100.0|0.0 0.0 -> 0.0 0.0|" "$(tail -n +2 "$T/log" | cut -d' ' -f2- | tr '\n' '|')"
  run G7_TRIGGER_GAIN=2 G7_TRIGGER_LOG="$T/log" G7_TRIGGER_LOG_KB=1 ./testbuild/main $(seq 1 1000) | trig > "$T/out"
  check "log capped at 1 KiB" yes "$([ "$(stat -c %s "$T/log")" -le 1024 ] && tail -1 "$T/log" | grep -q limit && echo yes)"
  check "still boosting after cap" "1998 2000" "$(grep -o '1998 2000' "$T/out")"
  check "unwritable log is harmless" "200 0 " "$(run G7_TRIGGER_GAIN=2 G7_TRIGGER_LOG=/nonexistent/x ./testbuild/main 100 0 | trig)"
}
suite; echo "plain: $pass checks passed"
O=$HOME/.local/share/Steam/steamrt64/gameoverlayrenderer.so
if [ -f "$O" ]; then pass=0; OVERLAY=$O; suite; echo "with Steam's overlay preloaded: $pass checks passed"; fi
