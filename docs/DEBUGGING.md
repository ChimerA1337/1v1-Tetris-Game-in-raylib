# Debugging tetorisu

All debug facilities are opt-in; the release build path is unchanged.

## Native debug binary

```
bash build.bash                 # release: ./tetorisu-linux (-O3)
DEBUG=1 bash build.bash         # debug:   build/tetorisu_debug (-g -O0 -fsanitize=address,undefined)
```

Run under a debugger:

```
gdb --args build/tetorisu_debug        # or: lldb build/tetorisu_debug
(gdb) run
```

Enable core dumps so crashes leave a core to inspect (`gdb build/tetorisu_debug core`):

```
ulimit -c unlimited
```

The debug binary also installs SIGSEGV/SIGABRT/SIGFPE handlers: on a crash it
writes the input replay ring + rng seed + last dbgLog lines to
`runs/crash_<timestamp>/replay.txt` (and stderr) before re-raising.

## Replay record / replay (headless)

```
./run_tests --replay-record runs/my_session.txt   # record a scripted session
./run_tests --replay-check  runs/my_session.txt   # replay twice + scripted run,
                                                  # assert identical final hash
```

A replay file is plain text: `seed`, event count, then `frame input` lines.
The unit test `test_replay_determinism_same_seed_same_hash` proves
same seed + same inputs -> same final state hash.

## Web (wasm) debug build + crash overlay

```
DEBUG=1 bash web/build-wasm.sh    # -> web/out-debug/ (release web/out/ untouched)
```

Debug build adds `-O1 -g -s ASSERTIONS=2 -s SAFE_HEAP=1 -s STACK_OVERFLOW_CHECK=2
-s ABORT_ON_WASM_EXCEPTIONS=0`; the `.wasm` carries DWARF `.debug_*` sections, so
browser devtools map traps back to C source lines. Serve the folder and open
`tetorisu.html?debug=1`: window.onerror / unhandledrejection then show an overlay
with the error + replay ring + last 100 dbgLog lines, and
`window.__tetorisuCrashDump()` returns the same dump as a string.

The default build keeps the anon-key bundle checks (`sb_secret_` must be absent,
exactly one `sb_publishable_` in the .data); the debug build runs the same checks
on `web/out-debug/`.
