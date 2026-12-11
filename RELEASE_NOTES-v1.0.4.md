# Crysis MTO v1.0.4

## What changed

Since v1.0.3, the Steam release's 64-bit game runs with the mod from Steam's
own launch option.

- Steam's Play button offers "Play Crysis", the 32-bit game, and an unnamed
  option below it, the 64-bit game. The 64-bit game crashed about 10 seconds
  after it started, with or without the mod: at the end of its start-up, the
  64-bit `CrySystem.dll` runs a leftover SecuROM check, and when the check
  fails it turns on the processor's floating-point exceptions, so the game
  stops at its first rounded result. With Steam's launchers it failed every
  time in our tests, and the same with `crysis64.exe` started directly.
- The plugin now skips that check as C1-Launcher does: while `CrySystem.dll`
  loads, before its start-up runs, it fills the check's 22 bytes with NOPs.
  It first makes sure they are that check: the bytes occur once in the DLL's
  code, their call goes through its import of `_controlfp`, and the function
  they call loads a library. If anything differs, it leaves the code alone
  and `optiperf.log` says why; when it skips the check, the log says
  "SecuROM's check skipped".
- The plugin has to be loaded before `CrySystem.dll` starts up, which the
  archive's `version.ini` (since v1.0.3) sees to. With an ASI loader of your
  own, set `DontLoadFromDllMain=0` under `[GlobalSets]` in its ini.
- `[SecuROMCheck] Mode=off` in `optiperf.ini` leaves the check in. The 32-bit
  game has no such check. GOG's C1-Launcher and CryMP's client skip it
  themselves; with them nothing changes, apart from the plugin getting there
  first.

To update an installed v1.0.3, replace `optiperf.asi` and `optiperf.ini` in
`Bin32` and `Bin64`; the loader and `version.ini` are unchanged.

## Release archives

- `Crysis-MTO-v1.0.4-plugin-only.zip` contains the plugin and its
  configuration for both games (`Bin32`, `Bin64`), the project license,
  documentation, the notices of the libraries linked into the plugin, and
  payload hashes, for installations that already have an ASI loader.
  SHA-256:
  `0163327FCB04BA3242D2A7F9E11949B7E3B1705056F7A4118FCCA97B4CCAAECF`
- `Crysis-MTO-v1.0.4-with-Ultimate-ASI-Loader-v9.7.4.zip` additionally
  contains the pinned loader for both games (as `version.dll`), its settings
  (`version.ini`) and its MIT notice.
  SHA-256:
  `65F7E2CA01DB9288CFCD148D0CB8BF6BF0A7AC9B16802E53003FBF4F951313E0`

## Validation

- Reference build: the GOG release of Crysis 1.2.1 (build 6156), as for
  v1.0.3. The SHA-256 of its files whose code or tables the supplied settings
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
  - `Bin32`: `F1244D639E86309C50123FF9286D3351058EAFA8481B8E42BF54E4B65B171761`
  - `Bin64`: `B578E8108A454A07239984A15E1DA16C60FEBED832382EC7185A1F2AA5FE2A97`
- Ultimate ASI Loader v9.7.4 SHA-256 (the release's `dinput8.dll`, bundled as
  `version.dll`), unchanged:
  - x86: `EC2F4824ECA58DD40F425756A4A7CEC77B8E381F21D11D7C846EC4B339B617AB`
  - x64: `031A3E5576D91DCE1E438D36B9A3D462C7334AB4791990A8FF1E3DDC0E132DAF`
- `version.ini` SHA-256 (both folders), unchanged:
  `330D05806D57E7FF57E4ED39B45524E02E5134CA750EAFA0C981007C108FC993`
- Unit tests, among them the new one for the check, on the reference build's
  `Bin64\CrySystem.dll` mapped without running it: the check found at
  `+0x470B9`, where C1-Launcher patches; only its 22 bytes changed; found
  skipped on a second pass; refused after a one-byte change. In Crysis
  Warhead's 64-bit `CrySystem.dll`, which has no such check, nothing is found.
- The release package was installed into a fresh copy of the GOG release's
  binaries and started through Ultimate ASI Loader, without the development
  launcher, in 15 timedemo launches with the HUD on. In every one the loader
  loaded the plugin while `CrySystem.dll` loaded, and in the 64-bit ones the
  plugin skipped the SecuROM check before C1-Launcher wrote the same bytes:
  - the 32-bit game (DX9 and DX10) and the 64-bit game with DX9 kept the render
    thread and the worker threads off by themselves, with the particle fix and
    the allocator on. The 32-bit game with DX10 crashed once, on the game's
    physics thread (see below);
  - the 64-bit game with DX10 ran the render thread, the two threads' cores and
    both worker parts on island, village, ice, harbor and ascension, and with
    the game's frame rate display on, none with an exception; every answer the
    render thread predicts was exact, apart from the frame statistics on
    island (draw calls and polygons), which it gives a frame late by design.
    Island ran at 223 fps and village at 135 in the second pass;
  - with the game limited to fewer processors (village's benchmark, against
    the allocator alone on the same processors): 4 cores with both their
    threads 128 against 90 fps (x1.42), one thread on each of 4 cores 118
    against 99 (x1.18), 2 cores 116 against 95 (x1.23). As before, the thread
    placement stayed off by itself in the last two.
- CryMP's client v27 on the same installation, none with an exception: the
  64-bit client's island benchmark at 198 fps and village's at 119 in the
  second pass, with the same parts on as with v1.0.3; a level unloaded and
  loaded again, then the game quit: CryMP's C runtime freed 122 of the
  allocator's blocks and they went back to it, as before; the 32-bit client's
  island benchmark at 153 fps, and `+disconnect`, clean.
- The Steam release, its install copied and the archive extracted into it,
  none with an exception: the loader loaded the plugin with Steam's 32-bit
  launcher (island 131 fps and ice 95 in the second pass; that launcher
  starts the DX10 renderer) and with its 64-bit ones, which now play the
  benchmark through: the plugin skipped the SecuROM check, and island ran at
  148 fps with Steam's SecuROM launcher and 158 with `crysis64.exe` started
  directly, with the render thread, the two threads' cores and both worker
  parts on, and every predicted answer exact apart from the frame statistics.
  Alternated with GOG's C1-Launcher on the same files (island, 4 launches of
  each): 136-191 fps with Steam's two launchers, 159-215 with C1-Launcher,
  within what this machine varies from one launch to the next.
- The 32-bit game's crash: in one of the launches above, the 32-bit game with
  DX10 crashed 20 seconds in, as island's benchmark started playing, on the
  game's physics thread (an access violation in `CryPhysics.dll`, at the end
  of an array's mapped memory). It isn't new: in 20 more launches, v1.0.3's
  and v1.0.4's plugins alternated in the same installation, each crashed once
  at the same point (v1.0.3's at the same instruction). The 32-bit code is
  v1.0.3's; the SecuROM check is skipped on the 64-bit game only. In 40 more
  launches, the supplied settings crashed once in 20, and with the allocator
  off none in 20: too few to tell, though it may be an overrun in the engine
  that the replacement allocator turns into a crash. No 64-bit launch
  crashed.
- Before packaging, the development build of the same code, over v1.0.3's
  archive in fresh copies of the installs: with Steam's 64-bit launcher, the
  Contact and Recovery benchmarks (Recovery with the HUD) played through, and
  so did Contact with `crysis64.exe` started directly. With the check left in
  (`Mode=off`), the game crashed 14 seconds after it started, as before. The
  32-bit game, GOG's C1-Launcher and CryMP's client ran as before.
- A play session with the Steam release's 64-bit game through Steam's own
  launcher (that development build: a save loaded in Contact, played, then
  quit from the menu): clean, no exception.
- The two archives contain the same `optiperf.asi`, `optiperf.ini`, loader and
  `version.ini` files, byte for byte, as the package these tests ran.
