# Crysis MTO v1.0.5

## What changed

Since v1.0.4, the mod runs under fholger's Crysis VR mod, and the 64-bit game
sets aside more memory for the engine, so it no longer crashes when
high-resolution texture mods fill the rest.

- [fholger's Crysis VR mod](https://github.com/fholger/crysis_vrmod) (v1.1.1)
  now runs with the plugin; v1.0.4 froze at the VR mod's first frame. The VR
  mod draws the two eyes one after the other in each frame and hands them to
  the headset itself, which the render thread doesn't allow for yet. The
  plugin now recognizes the VR mod (`optiperf.log` says "the VR mod is
  loaded") and keeps the render thread off under it; the allocator, the
  particle fix and the worker threads stay on.
- Without the plugin, the 64-bit game through the VR mod crashed at the
  level's start in our tests, as the 64-bit game does on its own; with it, it
  runs at the frame rate of the allocator alone. Tested with a simulated
  headset, not yet with a real one.
- `[VRMod] Mode=ignore` in `optiperf.ini` turns the detection off, for
  development (the headset's picture breaks). Close RivaTuner Statistics
  Server (it comes with MSI Afterburner) before starting the VR mod: its
  overlay stops it with "Cannot sync textures between the game and the VR
  runtime".
- The 64-bit engine can only use memory below 4 GB: it cuts some of its
  pointers to 32 bits. The plugin therefore reserves address space there for
  the engine's allocator when the game starts, and adds more when that fills
  up. Direct3D and the graphics driver take memory from the same space, lowest
  addresses first, and they can use memory above 4 GB.
- With "Original Style HD" and "Graphical Fidelity Levels" installed (a
  player's report on Nexus), the 64-bit game crashed while harbor loaded, twice
  out of two. During the load the driver had taken everything below 4 GB that
  the plugin hadn't reserved (over 2 GB: its own blocks, CPU copies of the 4K
  textures and its shader cache), so when the engine needed more there was no
  room left, it got memory above 4 GB, and it crashed a few seconds later.
- `[Allocator] LowMemoryMB` in `optiperf.ini`, the space reserved when the game
  starts, goes from 1536 to 3072 MB. It is address space only: no memory is
  used until the engine needs it. The driver then keeps about 700 MB below
  4 GB and puts the rest above it. With v1.0.4, setting `LowMemoryMB=3072` in
  `Bin64\optiperf.ini` does the same. The 32-bit game is unchanged (it has no
  such limit inside its 4 GB), and didn't crash with these mods either way.

To update an installed v1.0.4, replace `optiperf.asi` and `optiperf.ini` in
`Bin32` and `Bin64`; the loader and `version.ini` are unchanged.

## Release archives

- `Crysis-MTO-v1.0.5-plugin-only.zip` contains the plugin and its
  configuration for both games (`Bin32`, `Bin64`), the project license,
  documentation, the notices of the libraries linked into the plugin, and
  payload hashes, for installations that already have an ASI loader.
  SHA-256:
  `14594ECF9F0F68C558E31A11BB4A66E69CD465D2DECF7BF2224C5E665C1C6289`
- `Crysis-MTO-v1.0.5-with-Ultimate-ASI-Loader-v9.7.4.zip` additionally
  contains the pinned loader for both games (as `version.dll`), its settings
  (`version.ini`) and its MIT notice.
  SHA-256:
  `3D3386FD3D7A0C7A1C49EC37CA2F7E590BF038C3C6646BA7974BBA5D6E44874E`

## Validation

- Reference build: the GOG release of Crysis 1.2.1 (build 6156), as for
  v1.0.4. The SHA-256 of its files whose code or tables the supplied settings
  change:

  | File | SHA-256 |
  | --- | --- |
  | `Bin32\CrySystem.dll` | `89872EF3D86DEBD8A189EF703150EF775ED45CA16041FF8DF76734B7AE9C29C8` |
  | `Bin32\CryRenderD3D9.dll` | `C162697AC29EB82C1813F5F611C16F34E059AB71E4F2071368A0F60FD5AE784C` |
  | `Bin32\CryRenderD3D10.dll` | `1E0FC6E60FEB394EEB0EA5E4221227B539FC712A78A5B7B575640BBFF4C316C2` |
  | `Bin64\CrySystem.dll` | `F54900B261705ECC27F25F9310ADD669599A3AD2AD722919472DA45B6A621DAB` |
  | `Bin64\CryRenderD3D9.dll` | `008337B240C12EB6A15D78CF539FDEDC422915BA41BEC9146B1F53E77D138C40` |
  | `Bin64\CryRenderD3D10.dll` | `5BF35593A54DD77D9EB2397F9F98BABD63084F2AAFDD40A4D4C8BC297B19D9EA` |
  | `Bin64\Cry3DEngine.dll` | `AFA321AA307535149BBC08ABF8814C826DD720069DAD6D81837005BB1A84EC60` |
  | `Bin64\CryAnimation.dll` | `017D85E22FD1D25CA4F423695F8233C089CE81B8CE003C85732BCCD5917B1057` |
  | `Bin64\CryEntitySystem.dll` | `83B113206B917E4F1D064F9B994C42C25F16DC018F3CD596BDF4BE0D604AD1BD` |
  | `Bin64\CryGame.dll` | `7323A5DFD7147A40F3E359D007FD5B4537BB8054CF4AD314D234E83CF1C0818A` |
  | `Bin64\CryPhysics.dll` | `6BD9450999795E43917114F7BB38B3C7D82DF4643CB87FB7B57AD28B23D1F13E` |
  | `Bin64\CrySoundSystem.dll` | `ABE76E9FABA8212A9AB93FAC3F7FB772AEFAD82318B90DB9490E891D53B1AD21` |

  These identify the tested build; they are not checked. The plugin finds the
  code it changes by byte pattern and leaves off any part whose code differs.
  The Steam release's `Bin32` and `Bin64` game DLLs are byte-identical to
  these; its launchers differ.
- `optiperf.asi` SHA-256:
  - `Bin32`: `7077D126248168689DB17ACE507D3A6FF521B040A60712072A6EA049BC46B0DD`
  - `Bin64`: `6F843235462C9787706E351DCB32FFDEE05E64544C2E39CE45E8EFAA6DEAFCBC`
- Ultimate ASI Loader v9.7.4 SHA-256 (the release's `dinput8.dll`, bundled as
  `version.dll`), unchanged:
  - x86: `EC2F4824ECA58DD40F425756A4A7CEC77B8E381F21D11D7C846EC4B339B617AB`
  - x64: `031A3E5576D91DCE1E438D36B9A3D462C7334AB4791990A8FF1E3DDC0E132DAF`
- `version.ini` SHA-256 (both folders), unchanged:
  `330D05806D57E7FF57E4ED39B45524E02E5134CA750EAFA0C981007C108FC993`
- Unit tests passed, on the reference build's DLLs mapped without running
  them, as for v1.0.4.
- The release package was installed into a fresh copy of the GOG release's
  binaries and started through Ultimate ASI Loader, without the development
  launcher, in 15 timedemo launches with the HUD on. None had an exception or
  a warning, and the VR mod's detection found nothing, as it should:
  - the 32-bit game (DX9 and DX10) and the 64-bit game with DX9 kept the render
    thread and the worker threads off by themselves, with the particle fix and
    the allocator on;
  - the 64-bit game with DX10 ran the render thread, the two threads' cores and
    both worker parts on island, village, ice, harbor and ascension, and with
    the game's frame rate display on. Island ran at 212 fps and village at 128
    in the second pass;
  - with the game limited to fewer processors (village's benchmark, against
    the allocator alone on the same processors): 4 cores with both their
    threads 130 against 95 fps (x1.36), 2 cores 113 against 97 (x1.16). With
    one thread on each of 4 cores, one launch stalled for about 30 seconds:
    its render thread waited inside Direct3D or the driver while the graphics
    card idled, then the benchmark went on and finished (39 fps for the run,
    against 94 for the allocator alone). It didn't happen again in 24 more
    runs with that setting, with and without the VR mod's detection (117 and
    118 fps on average), nor in any earlier release's test. RivaTuner
    Statistics Server was running during that launch.
- The 64-bit game's reservation: 3072 MB below 4 GB in three regions when the
  game started, and no launch needed more. Direct3D and the driver kept about
  680 MB of their memory below 4 GB (besides about 340 MB of mapped files and
  modules) and put the rest above it. v1.0.4's 1536 MB had to grow by 256 MB
  on village's benchmark, without mods.
- The texture mods ("Original Style HD" with "Graphical Fidelity Levels") in a
  copy of the install, with this release's allocator and settings (the first
  1.0.5 build, before the VR mod's detection was added; the normal game doesn't
  run that code): harbor's benchmark twice (v1.0.4 crashed there twice out of
  two), at 133 and 123 fps, island, island with texture streaming off, village,
  and the 32-bit game's harbor, all clean.
- Speed against v1.0.4, alternated A-B-B-A twice in one installation (the first
  1.0.5 build), four benchmark runs a launch: island 193 against 184 fps,
  village 121 against 123, within what this machine varies from one launch to
  the next (161-212 fps on island, 108-130 on village).
- CryMP's client v27 on the same installation, none with an exception: the
  64-bit client's island benchmark at 174 fps and village's at 112 in the
  second pass. Under CryMP, whose own memory pool sits at 2 GB, the plugin
  reserved 2720 MB in four regions. A level unloaded and loaded again, then the
  game quit: CryMP's C runtime freed 122 of the allocator's blocks and they
  went back to it, as before. The 32-bit client's island benchmark ran at
  134 fps, and `+disconnect` was clean.
- The Steam release, its install copied and the archive extracted into it,
  none with an exception: the loader loaded the plugin with Steam's 32-bit
  launcher (island 144 fps and ice 92 in the second pass) and with its 64-bit
  ones, the SecuROM check skipped: island at 206 fps with Steam's SecuROM
  launcher and 177 with `crysis64.exe` started directly.
- fholger's Crysis VR mod (v1.1.1) with this archive, installed into a copy of
  the GOG release that holds the VR mod and started through the VR mod's
  `CrysisVR.exe`, with a simulated headset (a headless OpenXR runtime written
  for these tests), on island's benchmark, in 10 launches. Each found the VR
  mod (`optiperf.log`: "the VR mod is loaded") and kept the render thread off.
  Every frame was handed to the headset in order (about 4,840 a launch), none
  discarded, and both eyes' pictures were right.
  - In the 64-bit game, three launches each, rotated: the supplied settings,
    the allocator alone (the other parts turned off), and the supplied
    settings with v1.0.4's `LowMemoryMB=1536`. Their frame times were the same
    within the spread between launches (about 0.4 ms either way, of a median
    frame near 9 ms). About half of each frame is the two eyes' render work,
    which stays on the main thread.
  - With the supplied 3072 MB, the allocator reserved them below 4 GB in three
    regions (2048, 608 and 416 MB), and no launch needed more, warned or failed
    an allocation. The 32-bit game under the VR mod ran too. The same archive
    through the game's own `Crysis.exe` in that copy didn't find the VR mod and
    ran with the render thread on.
  - Earlier, with the development build of the same code: v1.0.4 froze at the
    VR mod's first frame, and without the plugin the 64-bit game crashed at the
    level's start.
- The two threads' cores under other programs' load
  (`FlushThreadPlacement=apart`, supplied since v1.0.0): with about 3.5 cores
  of other work running beside the game, island's benchmark kept 202 fps,
  where Windows' own scheduling fell to 164 (a Release build of the VR
  support's code, before the `LowMemoryMB` change; without the load it ran at
  v1.0.4's speed, 200 against 194 fps over 4 rounds).
- Play sessions with the package installed as a player does (GOG, the 64-bit
  game with DX10, through the loader), each quit from the menu: with this
  package, Recovery from a save; before it, with the first 1.0.5 build's
  package, Contact, then Recovery from a save. Both clean: no exception, no
  warning, and no more than the 3072 MB reserved at the start.
- The two archives contain the same `optiperf.asi`, `optiperf.ini`, loader and
  `version.ini` files, byte for byte, as the package these tests ran.
