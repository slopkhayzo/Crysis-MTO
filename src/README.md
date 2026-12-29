# optiperf

Runtime performance patches for Crysis (2007), shipped as an **ASI plugin** (`optiperf.asi`) loaded by Ultimate ASI Loader. Nothing in the game's files is modified.

This file and the code's comments refer to `research/` (the plan, the findings behind each part, measurements, test scripts): the author's working notes, which are kept out of this repository.

| Patch | What | Status |
|---|---|---|
| Particle batch fix | O(N²) search in `EF_AddParticlesToScene` replaced by a hash index with identical results | x86 + x64, DX9 + DX10 |
| Allocator | CrySystem's `CryMalloc`/`CryFree`/`CryRealloc` replaced by mimalloc (no global lock); on x64, engine memory kept below 4 GB, which makes the 64-bit game run | x86 + x64 |
| SecuROM check | The 64-bit `CrySystem.dll`'s leftover SecuROM check, which fails with the Steam release's own launchers and then turns on every floating-point exception (the game died about 10 s in), filled with NOPs as C1-Launcher does (`[SecuROMCheck] Mode=skip`) | x64 |
| Diagnostics | Logs crash-type exceptions, error boxes and `ExitProcess` with the engine call chain; records the engine's thread names | x86 + x64 |
| Call tracer (developer tool, off by default) | Counts calls through the engine's vtables per method, caller, call site and thread (x86: also times them); used to map the render-thread boundary | renderer: x86 DX10 + x64; all modules: x64 |
| Shadow pre-pass (Phase 2) | Renders the shadow casters before the renderer's flush instead of inside it, and replays their output into each shadow map; the first step towards a render thread, no speed-up on its own | x64 DX10 |
| Reflections before the flush (Phase 2) | Renders the ocean reflection's scene before the flush too, and replays it where the game draws it; part of the shadow pre-pass's settings | x64 DX10 |
| Far trees before the flush (Phase 2) | Generates the distant-vegetation sprites before the flush, and decides there how they are drawn; builds on the reflections | x64 DX10 |
| Render thread | The flush, then the HUD and the present, on a thread of their own while the main thread goes on with its next frame, its scene traversal included (`FlushThread=overlap`, `FlushThreadBarrier`, `FlushThreadRecord=beside`, `FlushThreadPresent`); the parts above and the snapshots below prepare and answer the flush's calls | x64 DX10 |
| Thread placement | The main thread and the render thread on a physical core each, the process's other threads kept off both (`FlushThreadPlacement=apart`) | x64 DX10 |
| Particle update | The 3D engine's particle emitters updated at once by worker threads and the main thread (`[ParticleUpdate]`) | x64 DX10 |
| Animation update | The characters' forward kinematics made at once by worker threads at the end of the entity update, one step late for the game's logic (`[AnimUpdate]`) | x64 DX10 |
| VR mod support | Under [fholger's Crysis VR mod](https://github.com/fholger/crysis_vrmod), which draws each eye with a flush of its own and hands both to the headset itself, the render thread and the shadow maps' parts stay off; the particle and animation workers, the particle fix and the allocator stay on (`[VRMod]`) | x64 DX10 (the 32-bit game: nothing to turn off) |
| Frame log (off by default) | The frame rate a second, the average and the lows (`[Debug] FrameLog`) | x64 (x86 untested) |

In the code's defaults the SecuROM check and the parts from the shadow pre-pass to the animation update are off, and the package's `optiperf.ini` turns them on; the frame log is off in both; the VR mod's detection is on in both.

**Supported:** Crysis 1.2.1 (build 6156, GOG/Steam). There are **no version or hash checks.** Each patch finds its target by byte pattern and verifies it once at hook time:

- member offsets are read from the matched code and must agree everywhere they appear;
- callees are matched by their own patterns;
- the allocator patch also checks that `CryGetMemSize` encodes the 4-byte header layout it relies on.

If anything differs, only that patch stays off, and `optiperf.log` says why.

## Install (players)

Run `package.ps1`, or take a release archive, and extract it into the Crysis folder. `Bin32` and `Bin64` each get `optiperf.asi` and `optiperf.ini`, and from the archive with the loader `version.dll` (Ultimate ASI Loader v9.7.4); the plugin-only archive is for a game that already has an ASI loader. Both archives' `README.txt` comes from [dist/README.txt](dist/README.txt).

UAL is installed as `version.dll` because `CrySystem.dll` imports that name (so do `winmm.dll`/`wininet.dll`), so the loader comes in with the first engine DLL. By default UAL loads the plugins at the executable's next call to one of the kernel32 functions it patched in the executable's imports; Crytek's own launchers (the Steam release's) never make one after that, so the archive's `version.ini` (`DontLoadFromDllMain=0`, since v1.0.3) makes UAL load them from its own DllMain instead, while `CrySystem.dll` is being loaded: mapped, not yet started. The plugin therefore patches whatever is already loaded and watches for later loads; the allocator copes with blocks allocated before it was installed, and the SecuROM check is skipped before CrySystem's start-up reaches it.

## Build and test (developers)

Needs Visual Studio 2022+ with the C++ x86/x64 tools (CMake and Ninja come with VS). mimalloc v2.5.2 and MinHook v1.3.4 are fetched by CMake at pinned tags.

```powershell
.\build.ps1 -Arch x86,x64                  # build\<arch>\: optiperf.asi, optiperf.ini, optiperf_launch.exe, tests
.\build\x86\particle_batch_test.exe        # differential test vs the game's own renderer code (x64: build\x64\..., Bin64)
.\build\x64\allocator_test.exe             # allocator outside the game: layout, realloc, x64 below-4 GB guarantee, pins, the executable's mode
.\build\x86\calltrace_test.exe             # call tracer outside the game (x64: build\x64\...)
.\build\x64\shadow_prepass_test.exe        # Phase 2: list handling, vtable counter, its code in Bin64's renderer and 3D engine
.\build\x64\securom_check_test.exe         # the SecuROM check skipped in Bin64's CrySystem.dll (and Warhead's, which has none)
.\package.ps1 -Version 1.0.4               # Release build + dist\Crysis-MTO-v1.0.4-plugin-only.zip and
                                           # -with-Ultimate-ASI-Loader-v9.7.4.zip (-SkipBuild: the binaries in build\release)
```

- `optiperf_launch.exe "<Crysis>\Bin32\Crysis.exe" -dx10` injects the plugin without installing UAL, for development. Use the matching architecture's launcher.
- `research/profiling/run_bench.ps1 -Launcher ...` runs the timedemos with it.
- `research/profiling/sandbox.ps1` creates a sandbox game root (copied `BinXX` plus a junction to `Game`) for testing with the real UAL without touching the install.

**Settings** live in `optiperf.ini`. Test scripts can override keys with environment variables:

| Key | Values | Environment variable |
|---|---|---|
| `[ParticleBatch] Mode` | `fast` · `verify` · `off` | `OPTIPERF_PARTICLE_BATCH` |
| `[ParticleUpdate] Mode` | `off` (default) · `on` (x64: the 3D engine's particle emitters updated at once by worker threads and the main thread, at the particle manager's first update call; its liveness checks and octree registrations go on in its order; the sound system, physical entities' creation and changes, ray tests, an emitter's first vis-area lookup, shared meshes' and characters' `AddRef` and the profiler's registration made one at a time, their `Release` on the main thread after the batch; a worker's `GetCamera` answered with the main thread's; needs `[ShadowPrepass] Mode` other than `off`, not with `[Debug] TraversalCensus`; off by itself when the physics or the sound system isn't the game's own, as with CryMP's client, which brings its own) · `serial` (the same batches on the main thread alone) · `time` (the game's own update, timed in the log) | `OPTIPERF_PARTICLE_UPDATE` |
| `[ParticleUpdate] Workers` | `auto` (default: the processors `FlushThreadPlacement=apart` leaves to the other threads less one, else half the process's less one; at most 4) · `1`-`8` | `OPTIPERF_PARTICLE_UPDATE_WORKERS` |
| `[ParticleUpdate] Priority` | `normal` (default) · `above` (the workers' thread priority, a test) | `OPTIPERF_PARTICLE_UPDATE_PRIORITY` |
| `[AnimUpdate] Mode` | `off` (default) · `on` (x64: the characters' forward kinematics wait for the end of the entity system's update, then made at once by worker threads and the main thread, the post-processes after them on the main thread; the game's logic reads a pose one step old; not the local player's character or first-person weapons) · `serial` (the same on the main thread alone, for comparisons) · `time` (as in the game, its times logged) · `verify` (`on`, each pose made again on the main thread and compared, a test) | `OPTIPERF_ANIM_UPDATE` |
| `[AnimUpdate] Workers` | `auto` (default: as `[ParticleUpdate] Workers`) · a number, 1-8 | `OPTIPERF_ANIM_UPDATE_WORKERS` |
| `[Allocator] Mode` | `mimalloc` · `off` | `OPTIPERF_ALLOCATOR` |
| `[Allocator] LowMemoryMB` | x64 reservation below 4 GB, default 3072 (1536 before v1.0.5) | `OPTIPERF_ALLOCATOR_LOW_MB` |
| `[Allocator] Owners` | `off` · `on` (x64, a diagnostic: each block keeps the code that allocated it; the pointer census needs it) | `OPTIPERF_ALLOCATOR_OWNERS` |
| `[SecuROMCheck] Mode` | `off` (default; with the check found, the log says it was left in) · `skip` (x64, set in the package's `optiperf.ini`: the 64-bit `CrySystem.dll`'s SecuROM check filled with NOPs when the DLL is loaded, as C1-Launcher does; NOPs there already, from C1-Launcher or CryMP's client: nothing to do) | `OPTIPERF_SECUROM_CHECK` |
| `[VRMod] Mode` | `auto` (default: under fholger's VR mod, a loaded module exporting `CryVRInitD3DHooks`, `[ShadowPrepass]` keeps only its `EF_EndEf3D` hook, for the particle and animation workers: no render thread, no shadow-map hooks) · `ignore` (as without it: the headset's picture breaks; for development) | `OPTIPERF_VR_MOD` |
| `[Debug] Diagnostics` | | `OPTIPERF_DIAGNOSTICS` |
| `[Debug] NoDialogs` | log and auto-answer error boxes (set by `run_bench.ps1`) | `OPTIPERF_NO_DIALOGS` |
| `[Debug] FramePhases` | `off` · `on` (x64, a diagnostic: the main thread's frame timed by phase, and marked in call traces) | `OPTIPERF_FRAME_PHASES` |
| `[Debug] FrameLog` | `off` (default) · `on`: the frame rate, in any mode: a line a second in `optiperf_frames.csv` next to the log (fps, the longest frame, paused frames), the average, the 1 % and 0.1 % lows and the longest frame in the log | `OPTIPERF_FRAME_LOG` |
| `[Debug] ProducerTiming` | `off` · `on` (x64, a diagnostic: the main thread's calls into the renderer's producer methods timed, per frame phase with `FramePhases=on`; not with the call tracer nor `FlushThread=overlap`) | `OPTIPERF_PRODUCER_TIMING` |
| `[Debug] TraversalCensus` | `off` (default) · `casters` · `fields` · `particles` (x64, a diagnostic for moving work off the main thread: on a few frames, what the main thread reads and writes of the engine's memory in the 3D engine's shadow casters' walk and in the rest of its scene drawing, page by page with the code and call chain, into `traversal_census.tsv` next to the log; `TraversalCensusEvery` (400), `TraversalCensusMax` (3); needs `[Allocator] Owners=on`; run with `FlushThreadRecord=off` and `FlushThreadPresent=off`) | `OPTIPERF_TRAVERSAL_CENSUS`, `_EVERY`, `_MAX` |
| `[Debug] ProcessAffinity` | empty (default: the mask is left as the launcher set it, and logged) · a hex mask, e.g. `FE` (a test: the process's processors set at the plugin's start, as GOG's "Launch Crysis" shortcut sets them) | `OPTIPERF_PROCESS_AFFINITY` |
| `[Log] File` | | `OPTIPERF_LOG` |
| `[Trace] Modules` | empty (off) · `renderer` · `all` · DLL list | `OPTIPERF_TRACE` |
| `[Trace] Timing` | `1` (x86) · `0` | `OPTIPERF_TRACE_TIMING` |
| `[Trace] MarkFile` | file whose size each snapshot records (`run_bench.ps1` passes the timedemo log) | `OPTIPERF_TRACE_MARK` |
| `[Trace] InternalSites` | empty · one traced DLL's name: its calls from itself are counted per call site too (slower) | `OPTIPERF_TRACE_INTERNAL_SITES` |
| `[ShadowPrepass] Mode` | `off` · `on` · `verify` (on, plus a check of every caster call's inputs) · `compare` (renders twice, compares outputs) | `OPTIPERF_SHADOW_PREPASS` |
| `[ShadowPrepass] At` | `flush` (before the flush: the goal) · `shadows` (right before the shadow maps, for comparison) | `OPTIPERF_SHADOW_PREPASS_AT` |
| `[ShadowPrepass] Reflections` | `off` · `observe` (log only) · `on` · `verify` (on, plus a check of each replayed reflection's inputs); needs `Mode` other than `off` | `OPTIPERF_SHADOW_PREPASS_REFLECTIONS` |
| `[ShadowPrepass] FarTrees` | `off` · `on` · `verify` (on, plus generating them in the flush again to compare); needs `Reflections=on` or `verify` | `OPTIPERF_SHADOW_PREPASS_FARTREES` |
| `[ShadowPrepass] DynTextures` | `off` · `on` · `verify` (on, plus a check of each update's inputs at the flush's call); needs `Reflections=on` or `verify` | `OPTIPERF_SHADOW_PREPASS_DYNTEXTURES` |
| `[ShadowPrepass] Environment` | `off` · `on` · `verify` (on, plus each answer checked against the 3D engine's); needs `Mode` other than `off`, meant for `Reflections=on` or `verify` | `OPTIPERF_SHADOW_PREPASS_ENVIRONMENT` |
| `[ShadowPrepass] Particles` | `off` · `on` · `verify` (on, plus the flush's own `SetVertices` call recorded and compared); needs `Mode` other than `off` | `OPTIPERF_SHADOW_PREPASS_PARTICLES` |
| `[ShadowPrepass] Skinning` | `off` · `on` · `verify` (on, plus vanilla's call into scratch outputs, compared with the record); needs `Mode` other than `off` | `OPTIPERF_SHADOW_PREPASS_SKINNING` |
| `[ShadowPrepass] Materials` | `off` · `on` · `verify` (on, plus each answer checked against the 3D engine's); needs `Mode` other than `off` | `OPTIPERF_SHADOW_PREPASS_MATERIALS` |
| `[ShadowPrepass] Cvars` | `off` · `on` · `verify` (on, plus each answer checked against CrySystem's); needs `Mode` other than `off` | `OPTIPERF_SHADOW_PREPASS_CVARS` |
| `[ShadowPrepass] System` | `off` · `on` · `verify` (on, plus each answer checked against CrySystem's); needs `Mode` other than `off` | `OPTIPERF_SHADOW_PREPASS_SYSTEM` |
| `[ShadowPrepass] Lights` | `off` · `on` · `verify` (on, plus a search for pointers to the originals left, and a check that none changes during the flush); needs `Mode` other than `off` | `OPTIPERF_SHADOW_PREPASS_LIGHTS` |
| `[ShadowPrepass] EngineData` | `off` · `on` · `verify` (on, plus the same searches and checks as `Lights`); needs `Mode` other than `off`, the far trees' texture sets need `FarTrees=on` | `OPTIPERF_SHADOW_PREPASS_ENGINE_DATA` |
| `[ShadowPrepass] FlushThread` | `main` (default) · `worker` (the renderer's outer flush on a thread of its own while the main thread waits: the render thread's groundwork, no speed-up) · `overlap` (the main thread goes on beside it until its first renderer call that the render queue doesn't take: a test of the barrier version); x64, needs `Mode` other than `off` | `OPTIPERF_SHADOW_PREPASS_FLUSH_THREAD` |
| `[ShadowPrepass] FlushThreadBarrier` | `off` (default) · `on` (with `overlap`: `BeginFrame` taken, the 3D engine's next `RenderWorld` the barrier, the main thread going on into its next update beside the flush; a test, until the console's commands are gated) | `OPTIPERF_SHADOW_PREPASS_FLUSH_THREAD_BARRIER` |
| `[ShadowPrepass] FlushThreadHangExit` | `off` (default) · `on` (tests: with no flush for 20 s after the last, the game ends; the main thread's place is logged after 10 s either way) | `OPTIPERF_SHADOW_PREPASS_FLUSH_THREAD_HANG_EXIT` |
| `[ShadowPrepass] FlushThreadPlacement` | `default` (default: the OS places the main thread and the flush's worker) · `apart` (set in the package's `optiperf.ini`: each on a physical core of its own, the process's other threads kept off both; the cores among the whole ones in the process's mask, of the most performant efficiency class, in one last-level cache, not processor 0's, at least two left for the rest); with `worker` or `overlap`, the report says where the two ran at the hand-offs either way | `OPTIPERF_SHADOW_PREPASS_FLUSH_THREAD_PLACEMENT` |
| `[ShadowPrepass] Census` | `off` · `on` (a diagnostic, the pointer census, on one flush in `CensusEvery`, default 64); needs `Mode` other than `off` and `[Allocator] Owners=on` | `OPTIPERF_SHADOW_PREPASS_CENSUS`, `OPTIPERF_SHADOW_PREPASS_CENSUS_EVERY` |
| `[ShadowPrepass] CensusChanges` | `off` · `on` (with the census: which of its targets the flush writes, and which the next frame writes before the next flush) | `OPTIPERF_SHADOW_PREPASS_CENSUS_CHANGES` |
| `[ShadowPrepass] CensusReads` | `off` · `on` (with the census: every access to its targets in the census flush, not just each page's first; slow; turns `CensusChanges` on) | `OPTIPERF_SHADOW_PREPASS_CENSUS_READS` |

## Patch notes

**Particle batch fix** (`particle_batch.cpp`, logic in `particle_batch_index.h`). For each particle container, `EF_AddParticlesToScene` looks for an earlier `CRenderObject` with identical batching state, using two linear scans over everything queued this pass. The replacement keeps the three outcomes and their side effects:

1. object already queued → return it;
2. first equal earlier object → recycle the new one, return the earlier one;
3. otherwise append.

Candidates come from a hash index keyed on exactly the compared fields:

- buckets are insertion-ordered, so "first match wins" still holds;
- floats are normalised like IEEE `==` (±0, and denormals under DAZ);
- the x64 build compares NaN as *equal* (its `ucomiss` isn't followed by a parity check), so NaN objects become wildcards there;
- both list updates go through the game's own `PodArray::Add`.

Verification:

- the differential test reports 0 divergences in 2.2 M calls per renderer and architecture, including merges, resubmissions, NaN, ±0 and DAZ;
- in-game verify mode found 0 mismatches.

**Allocator** (`allocator.cpp`). The original CrySystem allocator has two problems:

- the small-block pool takes one global spinlock for every allocation;
- on x64 it stores free-list links as 32-bit values, which corrupts the lists once memory comes from above 4 GB. That is the crash at level load.

The replacement keeps the original block contract (an `int` size header at `p-4`, `allocated = size + 4`, `CryFree` returns `size + 4`) and gives 16-byte alignment. Pointers mimalloc doesn't own go back to the original functions.

Each engine module takes the six memory functions from the executable first, if it exports them, and from `CrySystem.dll` otherwise. [CryMP's client](https://github.com/crymp-net/crymp-client) exports its own: the CRT heap's blocks, zero-filled, with no size header. When the executable exports all six, those are replaced instead of CrySystem's: our blocks are zero-filled as theirs were, and a block from before the hooks gets its size from their `CryGetMemSize` and goes back to their `CryFree`. CryMP's own code also frees some of these blocks with its C runtime: its vehicle factories take objects from `CryMalloc`, and its classes' destructors free them with `delete`, which worked because its `CryMalloc` was the same heap. So the executable's imports of `HeapFree`, `HeapReAlloc` and `HeapSize` are hooked too, before anything else, and bring our blocks back to the allocator. The render thread's pins depend on all this: they only work on the allocator's own blocks.

A diagnostics run showed that the 64-bit engine also truncates heap pointers *outside* the allocator: CrySystem's own init writes through a pointer cut to 32 bits. So on x64 all engine memory comes from address space reserved below 4 GB:

- free regions are found with `VirtualQuery` and the largest ones are reserved from the top;
- mimalloc may neither reserve new arenas elsewhere (`arena_reserve=0`) nor fall back to the OS (`disallow_os_alloc`);
- when the reservation fills up, more is reserved below 4 GB, while a free region of 128 MB is left there.

The reservation (`LowMemoryMB`, 3072 MB; 1536 MB before v1.0.5) is made at the plugin's start, before Direct3D and the graphics driver allocate. The OS hands the process memory bottom-up, so they take whatever is free below 4 GB first. With high-resolution texture mods ("Original Style HD" with "Graphical Fidelity Levels"), harbor's level load left nothing there: over 2 GB of the driver's blocks, CPU copies of the textures and the driver's shader cache mapping. The arena's refill then failed, the engine got memory above 4 GB and crashed, twice out of two. With 3072 MB reserved up front they keep about 700 MB below 4 GB and put the rest above it, which they handle: harbor with the mods, and the same without them, ran clean, and island's benchmark ran at the same speed.

**SecuROM check** (`securom_check.cpp`). At the end of the system's start-up (`CSystem::Init`, not in the editor or a dedicated server), the 64-bit `CrySystem.dll` loads `b64.dll` and calls its `chk(1)` (both names built from 2-byte pieces), which reads a token that the Steam release's SecuROM launcher (`Bin64\Crysis.exe`, which starts `Crysis64.exe`) leaves in the registry. When `chk` returns anything but 0, or the DLL or the function is missing, CrySystem calls `_controlfp(0, _MCW_EM)`: every floating-point exception on, and the game dies at its first inexact result, about 10 s in (`0xC000008F`). With the Steam release's own launchers it failed every time on the test machine, without the mod too. C1-Launcher (`MemoryPatch::CrySystem::RemoveSecuROM`, the GOG release's `Crysis.exe`) and CryMP's client fill those 22 bytes (`+0x470B9` in build 6156) with NOPs; `Mode=skip` does the same when the DLL is loaded, before its start-up runs. Before writing it checks:

- the bytes (`call <the check>; test eax,eax; je over; mov edx,8001Fh; xor ecx,ecx; call [<import>]`) occur once in CrySystem's code, between a jump that skips exactly them and the function's `mov al,1`;
- the indirect call's slot is CrySystem's import of `_controlfp`, by the import directory's names (so before the imports are bound too);
- the called function calls `LoadLibraryA`, `GetProcAddress` and `FreeLibrary` through CrySystem's imports.

The 22 bytes hold relative operands only, so relocation never touches them (the loader's notification can come before it). NOPs there already: nothing to do. The 32-bit `CrySystem.dll` has no such check, and neither has Crysis Warhead's 64-bit one (build 711). The test (`securom_check_test.cpp`) runs it on the game's own DLL mapped without running it: found at `+0x470B9`, the 22 bytes NOPs and nothing else changed, found skipped on a second pass, refused after a one-byte change, and nothing found in Warhead's.

**Call tracer** (`calltrace.cpp`, `calltrace_x64.asm`; results in `research/docs/renderer-boundary.md`).

- **Finding the vtables.** The tracer finds a module's vtables through MSVC RTTI and redirects every slot to a small thunk:
  - calls from inside the module only bump a counter, which lives on its own data page (counters next to thunk code made the game 3× slower through self-modifying-code flushes);
  - calls from other modules are counted per thread and per call site;
  - on x86 they are also timed, by swapping the return address for a stub. On x64 that would break exception unwinding, so x64 only counts.
- **Exceptions and tail calls.** Frames of calls that an exception unwound are detected and dropped (rules in the source). A tail call out of a timed call counts as a call from inside the module.
- **Output.** Once a second, changes go to `optiperf_trace_*.tsv` next to the log. `research/profiling/trace_report.py` turns them into per-frame tables, naming slots from RTTI and the Mod SDK interface layouts.
- **The flush (x64).** While the shadow pre-pass's `EF_EndEf3D` hook runs the original outer `EF_EndEf3D`, it marks the thread (`CallTrace_SetFlush`): call sites counted then carry bit 31 of their slot, and `trace_report.py --flush` keeps only those. The Phase 2 parts read vtable entries through `CallTrace_Original`, so they work with the tracer on.
- **Overhead.** About 85 cycles per traced call from another module; ~20 % frame time on island.
- **Test.** `calltrace_test` traces a test DLL and checks every result and count:
  - calling conventions, float/64-bit/struct returns, variadic calls;
  - callbacks, SEH exceptions across traced calls, tail calls, recursion;
  - several threads at once.
  Its `diag` switch also installs the crash diagnostics, whose `ExitProcess` hook faults inside ntdll at the end of this test program's own CRT exit; the game is not affected.

**Shadow pre-pass** (`shadow_prepass.cpp`, list handling in `shadow_prepass_lists.h`; details and results in `research/docs/shadow-prepass.md`). Phase 2's first step, x64 DX10 only, off by default. The renderer's flush (`EF_EndEf3D`) renders each shadow map's casters itself, calling back into the 3D engine.
- **`Mode=on`.** At the flush entry, the patch:
  - predicts which maps `PrepareDepthMap` will render, and for a point light's map which of its six sides;
  - renders their casters as its caster loop would: same `SRendParams`, renderer flags and nested recursion level. A point light's side culls them against its own camera, which the patch builds with the game's camera code;
  - moves the render items they produce into a stash (one per side), keeping their render objects alive until the flush ends.
  When `PrepareDepthMap` reaches such a map, a placeholder caster puts each side's stash back; the rest is the game's code. The geometry-shader path and frames with too few free render objects use the original code, as do point lights if their camera code isn't found.
- **`Mode=verify`.** Like `on`, but spy casters compare the inputs of every `Render` call the game's loop makes with what the pre-pass used, and each point-light side's camera with the game's. Identical on six levels, except one frame id in frames that render a water reflection first; with `Reflections=on|verify`, only in the first such frame of a game launch.
- **`Mode=compare`.** Renders twice and compares the outputs (affected by casters with per-call state).
- **`At=shadows`.** Runs the pre-pass at the start of the shadow pass instead, for comparison.
- **Performance.** Unchanged (the work moves): ice +0.7 %, island −0.3 %, core (point lights) +3.1 % within noise.

**Reflections before the flush** (`reflection_prepass.cpp`, driven by the shadow pre-pass's `EF_EndEf3D` hook; details and results in `research/docs/reflections.md`). Phase 2's second step, x64 DX10 only, off by default. The flush's preprocess stage updates the ocean's reflection through `FX_DrawToRenderTarget`, which runs the 3D engine's whole scene traversal (`I3DEngine::RenderWorld`) from inside the flush.
- **`Reflections=on`.** At the flush entry, before the shadow pre-pass, the patch runs the preprocess handler on a sorted copy of the preprocess list, after doing what `EF_EndEf3D` and its list processing would have done by then. `FX_DrawToRenderTarget` runs for real there (a dry run); its traversal's nested flush is captured instead of run (items, lights, fill lights, polygon count, and the camera, fog and sky-light setters it called, recorded through a copy of the renderer's vtable). Everything the dry run changed is put back. In the flush, `FX_DrawToRenderTarget`'s `RenderWorld` call replays the capture. Panoramas, far trees, other kinds of render targets and everything after them stay in the flush; a traversal that called an unexpected renderer method is not replayed but runs in the flush.
- **`Reflections=verify`.** Like `on`, and each replayed call's arguments, renderer state and the state its flush starts from are compared with the dry run's.
- **`Reflections=observe`.** Changes nothing; predicts and logs what the preprocess stage does.
- **Performance.** Unchanged (the work moves): harbor −1.8 %, within the demo's spread.

**Far trees before the flush** (also `reflection_prepass.cpp`; details in `research/docs/far-trees.md`). The flush calls the 3D engine twice for distant-vegetation sprites: `GenerateFarTrees` in the preprocess stage (the renderer's `GenerateObjSprites` builds the sprite quads from 3D-engine data and re-renders stale impostors), and `DrawFarTrees` while drawing (which decides whether `DrawObjSprites` draws them).
- **`FarTrees=on`.** The reflections' dry run also runs `GenerateFarTrees`, at its place in the stage, and the flush skips it. Right before the flush, `DrawFarTrees` runs with `DrawObjSprites` recorded instead of drawn; the flush's `DrawFarTrees` calls replay that record. A dry run stopped earlier (at a Flash or video texture's update) leaves the generation in the flush.
- **`FarTrees=verify`.** Like `on`, but the flush generates the sprites again and compares the quads with the early ones, and checks each draw decision against the 3D engine's.
- **`DynTextures=on|verify`.** The same for Flash and video textures on in-game screens: their updates (`CFlashTextureSource`/`CVideoTextureSource::Update`, which advance and render the movie) run in the dry run, and the flush's calls are skipped; verify checks each update's inputs at the flush's call. Without it, such an update stops the dry run, leaving it and everything after it (far trees) in the flush.

**Environment snapshot** (`env_snapshot.cpp`, with the vtable copy of `vtable_counter.h`; details in `research/docs/environment-snapshot.md`). While drawing, the flush reads the 3D engine's environment through `I3DEngine` getters: sun, sky and fog colours, the sun's direction, the view distance, the water level, fog settings, `GetGlobalParameter` (about 1,300 calls per frame).
- **`Environment=on`.** Right before the flush, each of the getters is called once (26 now: `GetWaterLevel` without a position; `GetGlobalParameter` for each parameter, noting which components it writes). The 3D engine's vtable pointer is then swapped for a copy whose getter slots answer from that capture until the flush returns. Some calls still go to the 3D engine:
  - calls from other threads, and positional calls at any position other than the renderer's camera position;
  - every call made after something that could change the answers ran inside the flush. That covers the 3D engine's update, its setters and a level load (their slots set a marker), and a scene traversal the reflection part didn't replay.
- **The positional calls** at the renderer's camera position are `GetWaterLevel`, `GetOceanWaterLevel`, `GetVisAreaFromPos` and the sun shafts' two queries on that vis area (`CVisArea`'s slots patched). `DebugDraw_PushFrustrum` is answered as the no-op it is.
  - **The ocean's height** (`ocean_snapshot.cpp`) moves inside the flush with the FFT ocean: the renderer steps the grid it is sampled from when it draws the ocean. So on that branch it is computed when it's asked for, from the grid as it is then. The 3D engine's `GetWave` is transcribed with the same single-precision operations, and calls MSVCR80's `floorf` through the 3D engine's import.
  - **`GetWaterLevel` there** is the higher of that height and the water volumes' share. The capture gets that share by calling `GetWaterLevel` once more with the ocean's height answered as a NaN, which its fold drops.
  - **Checks.** Both answers are checked against the 3D engine's own at each capture, and the unit test runs the game's `GetWave` against the transcription, bit for bit.

  Each getter's code is checked by pattern; one that differs is left to the 3D engine.
- **`TraceFogVolumes`** (`fog_snapshot.cpp`) takes the object's position. The capture copies what it reads: the fog volumes near the camera (their nodes), the camera box and the 3D engine's camera position. In the flush, the 3D engine's computation, transcribed from its machine code with the same single-precision operations, answers from the copies. It calls the 3D engine's ray-box test and MSVCR80's `sqrtf`/`expf` through the 3D engine's imports. Inside a replayed reflection's flush it takes the reflection's camera, where vanilla's traversal leaves the 3D engine's camera. The unit test runs the game's own code against it, bit for bit.
- **`Environment=verify`.** Like `on`, but each call also goes to the 3D engine, whose answer is compared and returned. All 125 M answers were identical on five levels, and no snapshot went out of date there. With far trees left in the flush, the renderer's impostor rendering sets the sky and sun colours inside it, and the marker drops the snapshot as intended. With `TraceFogVolumes`: 172.5 M answers identical on eight levels, among them 1.96 M fog traces, 1.02 M of those through fog volumes. With the positional calls: 173.4 M identical on eight levels.
- **Effect.** Traced with the flush marked, the calls between modules inside it fall to 1,879 per frame on island and 2,616 on village (5,674 and 6,319 after the far trees; 21,352 and 34,872 in vanilla).

**Particle vertices before the flush** (`particle_prepass.cpp`, record and replay in `particle_record.h`; details in `research/docs/particles.md`). While drawing, the flush's `CREParticle::mfPrepare` calls the particle container's `SetVertices` (3D engine), which updates the container, queues it for the particle thread, adds fill lights and writes its vertices through the renderer's allocator (`CAllocRender`, which grants min(request, buffer size) and draws the batch when it is full).
- **`Particles=on`.** Right before the flush, each particle element of the main pass's lists gets its `SetVertices` call with the context `mfPrepare` would make, a recording allocator that grants by the same rule, and the fill-light slot recorded (a vtable copy of the renderer). In the flush, `mfPrepare` runs with the vertex creator swapped for a replayer, which checks the context, adds the recorded fill lights and makes the recorded allocator calls on the real allocator, copying the recorded vertices and the indices rebased on the batch. An element prepared again (a shadow receiver) gets the same replay; what its `SetVertices` call would also do to the container, the per-frame counter update (and, if its pre-run computed the vertices itself, the particles' shares of the container's estimates, which the per-particle vertex function, hooked while the pre-runs run, records exactly), is applied right after the flush on the main thread, so the replay in the flush reads and writes only its records and the renderer. Elements not pre-run, or in another context, get vanilla's call.
- **`Particles=verify`.** Like `on`, plus the flush's own `SetVertices` call, recorded (its per-frame counters put back) and compared with the pre-run's; for a repeated prepare, also the counters it leaves against the update applied after the flush.

**Skinning poses before the flush** (`skin_prepass.cpp`, record and replay in `skin_record.h`; details in `research/docs/skinning.md`). While drawing a skinned batch, the flush asks the object's skinnable (a CryAnimation character or skin attachment, or a 3D-engine plant that bends) for its pose: `ISkinnable::GetSkeletonPose`, which returns pointers to its bone arrays and does that frame's animation work on the first call.
- **`Skinning=on`.** Right before the flush, each item the flush will draw skinned (level 1's lists, the shadow pre-pass's stashes, the reflections' captures; the element's own skinned test) gets one call per (skinnable, LOD, flags), the motion-blur flag predicted from the object motion-blur pass's lists. The outputs are filled with sentinels first, so the record knows which ones the call wrote. In the flush, the three classes' slot 2 (patched in their vtables) answers the renderer's calls from those records. A call that applies morph targets also gets their copy into the render mesh, made the way `MorphTargetCopy` makes it, from a copy the pre-run kept. Calls without a record keep vanilla's call.
  - **The bone copies.** The answers' pointers point at copies of what the chunks drawn with the record read: the bones by the chunks' bone ids, through a skin attachment's remap table, and that table's bytes. The motion-blur pose is copied only for the calls that read it. A character's motion-blur pose is computed once more before its copy if only one record returned it, because its first computation only sizes the array.
- **`Skinning=verify`.** Like `on`, but each answered call runs vanilla's, into scratch outputs, compared with the record. The comparison also covers what its pointers point at, against the copies, and for morph targets the targets it copied and the render mesh's stream after the copy. The answer is the record's, with the copies.

**Pointer census** (`census.cpp`, with the allocator's owner tags in `allocator.cpp` and `allocator_owners.cpp`; details in `research/docs/render-thread.md`). A diagnostic for the render thread: which pointers in what the flush works from lead into memory other modules own, and which of them the flush follows.
- **`Census=on`, with `[Allocator] Owners=on`.** Each engine block keeps the code that allocated it. Right before one flush in 64, the census scans for pointers into other modules' blocks, or into writable parts of their images. It scans the render objects and elements of the items the flush will draw, the level's lights, the renderer object, the renderer's statics (its writable sections), and the renderer's blocks those point at. For that flush, the target blocks' pages get `PAGE_GUARD`, and so do 1 KB after each pointer into the 3D engine's and the animation's statics (each page's protection is put back as it was). A vectored handler attributes the first access to each page (the channel, and the code that accessed it) and lets it go on. The report lists the channels, the followed ones first.
- **`CensusChanges=on`.** The census flush's targets (up to 4 KB of a block, 1 KB of a static) are also copied at the hand-off. They are compared right after the flush, then at the next flush's hand-off. For each followed channel the report gives how many targets were written in each window, at which offsets, and how many were freed or reused by then.
- **`CensusReads=on`.** Every access the flush makes to the guarded pages during the census flush (on the flush's thread) is recorded: the access is single-stepped (the trap flag) and its page guarded again after it, at most 200,000 times a census flush. The report adds, per followed channel, the 8-byte words the flush accessed, and those of them the next hand-off had written: what a render thread would read while the main thread writes it.

**Frame phases** (`frame_phases.cpp`; details in `research/docs/render-thread.md`). A diagnostic for the render thread: where the main thread's frame goes.
- **`[Debug] FramePhases=on`.** At the second flush, the game loop's four calls into CrySystem (`ISystem::RenderBegin`, `Update`, `Render`, `RenderEnd`) are patched in CSystem's vtable. With the flush hook, they cut the main thread's frame into parts: each one is timed, and the call tracer marks each call with the part it was made in (`trace_report.py --phases`). From each interval between two flushes, the report also estimates the frame with the flush on a render thread: beside the rest of the main thread's frame, or beside the next scene traversal as well.
- **`[Debug] ProducerTiming=on`.** The renderer's producer methods (`EF_GetObject`, a render mesh's `Render`, ...) go through hooks in their vtable slots, which time the main thread's outermost calls, per frame phase and apart at the flush's entry: what a replay of them would cost (the double-buffered frame, research/docs/render-thread.md §12). The hooks are registered with `CallTrace_SeeThrough`, so that the parts' vtable copies measure past them.

**Light snapshot** (`light_snapshot.cpp`, the copies' bookkeeping in `light_record.h`; details in `research/docs/render-thread.md`). For the render thread: the flush reads the 3D engine's dynamic lights (`CDLight`) and their shadow frustums through pointers, and the next frame's traversal moves and rewrites them.
- **`Lights=on`.** `EF_ADDDlight` is hooked to record each light the renderer is given (not a temporary on the stack: the reflection part copies those its captures keep). Right before the flush, every recorded light is copied, and so is every frustum the lights or the drawn objects point at. The lists between them (a light's frustums, a frustum's casters, an object's frustums) are copied into an arena, pointing at the copies. The renderer is pointed at the copies: its light lists, the reflections' captured lights, the drawn objects' `m_pLight` and frustum lists, its sun, light passes and current frustum, and the shadow pre-pass's stashes. After the flush, what it wrote into the copies is written into the originals, a 4-byte word at a time, except a word the original changed since the hand-off (another thread's write, which comes later in vanilla's order too), and every pointer goes back. The main thread's lights go into two records used in turn, so that those a next traversal adds while the flush runs go to the next hand-off.
- **`Lights=verify`.** Like `on`, plus a search for pointers to the originals the redirect missed, and to the copies kept after the flush. Each original is compared with a pristine copy after the flush, and the first that changed are logged with what they are.

**Engine data** (`engine_data.cpp`, the copies' bookkeeping in `range_copies.h`; details in `research/docs/render-thread.md`). For the render thread: the rest of the 3D engine's per-frame data the flush reads through pointers, which the next frame rewrites.
- **`EngineData=on`.** Right before the flush, these are copied, each with a pristine twin, and the renderer's pointers to them are pointed at the copies:
  - the sky's parameters (`CSkyLightManager +0x1A8`), with their texel data (copied again when its time stamp or place changes). The renderer's sky field, the shader constants' static, the reflections' recorded `SetSkyLightRenderParams` and the sky elements point at the copy;
  - the ocean (`COcean`, 0x3B0 bytes) with its fog volume's vertices and indices. Its grid's and fog's render objects and the fog's `CREWaterVolume` point at it;
  - the water volumes' parameters (`CWaterVolumeRenderNode +0x50`);
  - the render elements' custom data (`CREMesh +0x10`: the terrain sectors' texture coordinates, the big decals' parameters), 1 KB from each pointer, merged where they overlap;
  - with `FarTrees=on`, the terrain texture sets the far-tree sprite quads point at.

  After the flush, what it wrote into a copy is written into the original, and every pointer goes back. The copies stay until the flush after next (two sets used in turn): a pointer still at the last flush's copy at the next hand-off is put back and logged.
- **`EngineData=verify`.** Like `on`, plus the light part's searches and checks: pointers into the originals left after the redirect, pointers into the copies kept after the flush, what the flush wrote into the copies, and whether an original changed while it ran.

**Flush thread** (`flush_thread.cpp`; details in `research/docs/render-thread.md`). For the render thread: the parts answering the flush's calls on the flush's thread, before there is a render thread to run it beside the main thread.
- **`FlushThread=worker`.** The outer flush (`EF_EndEf3D` at level 1) runs on a thread of optiperf's own while the main thread waits for it. The worker starts at the first flush, with an 8 MB stack and the main thread's priority. The flush gets the main thread's floating-point control (MXCSR) and the C runtime's random seed (msvcr80's `rand` keeps it per thread, and the renderer calls it), and both come back with it. The call tracer's flush mark and phase are set on the worker. Every part answers the flush's calls on the flush's thread, and keeps its hand-off, pre-runs and captures on the main thread. A flush still running after 5 s is logged with where the worker is (its instruction and its stack's game call chain), and messages sent to the main thread are then let through.
- **`FlushThread=overlap`.** As `worker`, but the main thread goes on beside the flush. The renderer's gate (`render_gate.cpp`) puts every slot of the renderer's RTTI vtables through a thunk. A call the main thread makes while the flush runs waits for it to end and for optiperf's after-flush steps, then goes on. The render queue (`render_queue.cpp`) takes `EnableFog` and `DeleteRenderMesh` through their slots' thunks, without patching their code, and makes them at the join in their order. It lets nothing through when the reflections aren't rendered early, or when a part's verify mode calls vanilla's code in the flush. MXCSR and the random seed go to the worker but don't come back. A stall's log names the call where the main thread waits, with its call chain. The worker also watches the main thread: with no flush for 10 s after the last, it logs where the main thread is (its call chain, the queue's state, the after-flush step in progress). The parts' steps after the flush run at the join, wherever the main thread is: the allocator's pins (`allocator.cpp`) keep what they will write from being freed meanwhile (the frees made after them), and the particles' locks are tried rather than waited for. With `FlushThreadBarrier=on`, `BeginFrame` is taken too, and the 3D engine's `RenderWorld`, through a gate thunk added after the install, is the barrier. What CrySystem's console calls of the renderer's without a vtable is gated too (`console_gate.cpp`): beside the flush, a cvar set (the six cvar classes' setters), a command (`ExecuteString`) and the console's `Update` with queued commands join it first.

**Material snapshot** (`material_snapshot.cpp`, copies and transcribed getters in `material_record.h`; details in `research/docs/material-snapshot.md`). For objects with material layers (frozen, wet, cloaked), the flush's layer passes, `Renderer:SetupMultiLayers` and `Renderer:DrawShader_MultiLayers`, ask the 3D engine's material objects for their sub-materials, flags and layers (4,030 calls per frame on ice).
- **`Materials=on`.** Right before the flush, the materials of the objects with layers among the items it will draw are copied as the getters read them: flags, sub-materials, layers, and the layers' state and shader items. The ten getters' slots in the `CMatInfo`, `CMaterialLayer` and `CMatMan` vtables are patched. They answer the two functions' calls (found by their return addresses) from the copies, on the flush's thread inside the flush, with the getters transcribed from the machine code. `GetLayer(mask, usage)` also makes the 3D engine's note in the material (its active layer), right after the flush on the main thread: nothing in the flush reads it back, and so the flush writes no material. Every other caller goes to the 3D engine.
- **`Materials=verify`.** Like `on`, plus the 3D engine's own answer for each call, compared. 25.1 M calls were identical on eight levels.

**Cvar snapshot** (`cvar_snapshot.cpp`; details in `research/docs/cvar-snapshot.md`). The renderer reads other modules' console variables (`e_gsm_combined`, `ca_SphericalSkinning`, …) through `ICVar` pointers it keeps in statics: 128–530 calls per frame into CrySystem.
- **`Cvars=on`.** The getter and setter slots of the two cvar classes read there (`CXConsoleVariableIntRef`, `CXConsoleVariableString`) are patched. A call from the renderer's code on the flush's thread inside the flush is answered from that cvar's capture:
  - the cvars the renderer has asked for so far are read right before each flush (a string is copied into a buffer of optiperf's);
  - one asked for the first time is captured at that read, its one call into CrySystem;
  - a setter called inside the flush drops the captures for the rest of it.
- **`Cvars=verify`.** Like `on`, plus CrySystem's own answer for each call, compared. 9.96 M calls were identical on eight levels, and 6.97 M on four after the capture at the first read.

**System snapshot** (`sys_snapshot.cpp`, with the vtable copy of `vtable_counter.h`; details in `research/docs/system-snapshot.md`). While drawing, the flush reads CrySystem's getters: `ISystem::GetI3DEngine` before each 3D-engine getter, the timer's frame time, time scale and the frame's time, the view camera (about 1,100 calls per frame on village).
- **`System=on`.** Right before the flush, the 10 getters are called once (the view camera copied); the `CSystem` and `CTimer` objects' vtable pointers are swapped for counting copies whose getter slots answer from that capture until the flush returns. The real-time clock (`GetAsyncCurTime`) is answered by CrySystem's computation, with the timer's base and frequency taken then: the timer's frame start moves the base every frame. The setters' slots (the timer's frame start, scale, pause; `SetViewCamera`) mark it out of date when the flush's thread calls them (another thread's calls, such as the next frame's beside a render thread's flush, don't); other threads and `GetAsyncTime` go to CrySystem. A vtable's length counts slots that lead into any module's code: CryMP's client puts its own functions into two of `CSystem`'s (`Warning` and `GetLocalizationManager`).
- **`System=verify`.** Like `on`, plus CrySystem's own answer for each call, compared.

**VR mod** (`vr_mod.cpp`; the reduced hook in `shadow_prepass.cpp`). [fholger's Crysis VR mod](https://github.com/fholger/crysis_vrmod) (v1.1.1) starts the game from its own launcher, `CrysisVR.exe` (a C1-Launcher fork), which loads `Mods\VRMod\Bin64\VRMod.dll` (or `Bin32`) before `CrySystem.dll`. The mod hooks `CSystem::Render` and calls the game's twice a frame, once an eye, each with the renderer's flush. It copies each eye's back buffer out of the frame right after that eye, with its own Direct3D 10 calls, skips the second eye's shadow maps from its own hook of `PrepareAllDepthMaps` (`+0xBEE30`), and hands both eyes to the headset (OpenXR) from its hook of the swap chain's `Present`. The render thread would move the flush and the present away from those copies and that hook (v1.0.4 froze at its first frame under the mod), and the shadow pre-pass hooks the same function. So when `CryRenderD3D10.dll` loads, the plugin looks for a loaded module exporting `CryVRInitD3DHooks`. Under it, the shadow pre-pass hooks `EF_EndEf3D` alone, for the particle and animation workers' setup at each outer flush, and installs nothing else of the render thread's. The particle workers sit out the second eye by themselves: the mod sets bit 31 of `e_particles_debug` for it, which the particle manager's update tests before its loop. The report line also says how long the eyes' flushes take a frame: the work a render thread for this frame would take off the main thread, about half of it (5.1 ms of a 10.7 ms frame on island). There is no thread placement under the mod: the main thread alone on a physical core, as `FlushThreadPlacement=apart` places it beside the render thread, made frames about 1.7 ms slower in a test with other programs busy. It wasn't retried and the cause wasn't found: under a CPU load of our own, the flat game's placement lost nothing. Tested with a headless OpenXR runtime of our own (`research/profiling/nullxr`): every frame submitted in order, none discarded, both eyes' pictures right; the frame as long as with the allocator alone, within ±0.5 ms.

## Results

Built-in CPU timedemos, 1080p Very High, runs 1–3. Raw runs: `research/profiling/results/2026-10-16-particle-batch-fix`, `research/profiling/results/2026-10-16-asi-allocator`.

| Scene / build | Vanilla avg / min fps | optiperf avg / min fps |
|---|---|---|
| ice, x86 DX9 | 83.4–85.6 / 12–25 | 100.7–107.9 / 54–68 |
| ice, x86 DX10 | 87.4–88.8 / 19–30 | 113.2–116.3 / 68–71 |
| ice, x64 DX10 | crashes at level load | 113.4–120.7 / 68–79 |
| island, x86 DX9 | 170.7 / 108 | 174.9 / 111 |
| island, x86 DX10 | 187.8 / 120 | 186.0 / 132–142 |
| island, x64 DX10 | crashes at level load | 178.4 / 117 |

Run-to-run spread is about ±3 %. The allocator on its own is neutral in these single-threaded benchmarks (x86 ice through UAL: 104.9 fps off vs 100.7 and 104.6 on). The particle fix is the measurable gain today; the allocator is what makes x64 work and removes the global lock ahead of the multithreading phases.

## Layout

| Path | |
|---|---|
| `optiperf/dllmain.cpp` | plugin entry: config, log, diagnostics, loader notification, dispatch to patches, reporter thread, `InitializeASI` |
| `optiperf/scan.*` | pattern search in module code; a class's vtable by its RTTI name |
| `optiperf/hooks.*` | MinHook wrappers (all-or-nothing install) |
| `optiperf/config.*` | `optiperf.ini` + environment overrides |
| `optiperf/particle_batch*`, `optiperf/allocator.*`, `optiperf/diag.*` | the patches |
| `optiperf/calltrace.*`, `optiperf/calltrace_x64.asm` | the call tracer (developer tool) |
| `optiperf/shadow_prepass*` | the shadow pre-pass (Phase 2); list handling in `shadow_prepass_lists.h` |
| `optiperf/reflection_prepass.*` | reflections and far trees before the flush (Phase 2) |
| `optiperf/env_snapshot.*`, `optiperf/vtable_counter.h` | the environment snapshot (Phase 2); the counting vtable copy it, the reflections, the particles and the system snapshot use |
| `optiperf/fog_snapshot.*` | `TraceFogVolumes` over copies of the fog volumes, transcribed from the 3D engine (for the environment snapshot) |
| `optiperf/ocean_snapshot.*` | the ocean's height at a position from the renderer's FFT grid, `COcean::GetWave` transcribed from the 3D engine (for the environment snapshot) |
| `optiperf/material_snapshot.*`, `optiperf/material_record.h` | the material snapshot (Phase 2) |
| `optiperf/key_index.h` | the per-flush record index the skinning and material parts use |
| `optiperf/particle_prepass.*`, `optiperf/particle_record.h` | particle vertices before the flush (Phase 2) |
| `optiperf/skin_prepass.*`, `optiperf/skin_record.h` | skinning poses before the flush (Phase 2) |
| `optiperf/sys_snapshot.*` | the system snapshot (Phase 2) |
| `optiperf/cvar_snapshot.*` | the cvar snapshot (Phase 2) |
| `optiperf/census.*` | the pointer census (a diagnostic for the render thread) |
| `optiperf/frame_phases.*` | the main thread's frame timed by phase (a diagnostic for the render thread) |
| `optiperf/light_snapshot.*`, `optiperf/light_record.h` | the lights and shadow frustums copied for the flush (the render thread's groundwork) |
| `optiperf/engine_data.*`, `optiperf/range_copies.h` | the 3D engine's other per-frame data copied for the flush: sky, ocean, water volumes, custom data, terrain texture sets (the render thread's groundwork) |
| `optiperf/flush_thread.*` | the outer flush on a worker thread while the main thread waits, or beside it (the render thread's groundwork) |
| `optiperf/render_gate.*` | the renderer's gate: every vtable slot through a thunk that makes the main thread's calls wait for a flush running beside it |
| `optiperf/render_queue.*` | the main thread's renderer calls taken beside the flush and made when it ends |
| `optiperf/vr_mod.*` | fholger's VR mod found in the process (the reduced hook is in `shadow_prepass.cpp`) |
| `optiperf/allocator_owners.cpp` | the mimalloc block an address is in, for the allocator's owner tags (reads mimalloc's internal layout) |
| `launcher/` | development injector |
| `tests/` | differential test, allocator test, call tracer test (with its test DLL), shadow pre-pass test |
| `dist/` | files that ship in the package |
