#pragma once
// fholger's Crysis VR mod (github.com/fholger/crysis_vrmod). Its launcher (CrysisVR.exe, a C1-Launcher fork) loads the
// mod's game DLL (Mods\VRMod\Bin64\VRMod.dll, or Bin32) before CrySystem.dll and calls its CryVRInitD3DHooks. The mod
// then renders each frame twice, once an eye: its hook of CSystem::Render calls the game's twice, each with the
// renderer's flush, and copies each eye's back buffer out of the frame between them. It skips the second eye's shadow
// maps with a hook at CryRenderD3D10.dll +0xBEE30 (PrepareAllDepthMaps in the 64-bit build 6156) and hands both eyes to
// the headset (OpenXR) from its hook of the swap chain's Present.
//
// The render thread moves the flush and the present off the main thread, and the shadow pre-pass hooks the same
// function; that frame doesn't allow for either yet. Under the mod the shadow pre-pass keeps only its flush hook, for
// the particle and animation workers' setup (shadow_prepass.cpp); the memory allocator and the particle fixes don't
// touch what the mod changes.
//
// [VRMod] Mode = auto (default: look for it) | ignore (as without it: for development)   (env OPTIPERF_VR_MOD)
//
// No thread placement under it: the main thread alone on a physical core, the others kept off it (as
// FlushThreadPlacement=apart places the main thread beside the render thread), made frames ~1.7 ms slower in a test
// (~10 ms frames, other programs busy on 1-3 cores). Not retried, cause not found: under a synthetic CPU load the flat
// game's placement lost nothing.

#include <cstddef>

namespace optiperf {

// Whether the VR mod is loaded in the process (a module that exports CryVRInitD3DHooks), unless Mode=ignore. `where`
// gets the module's file name (n characters at most), if it isn't null.
bool VrMod_Present(wchar_t* where, size_t n);

}  // namespace optiperf
