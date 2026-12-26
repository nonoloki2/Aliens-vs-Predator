[🇧🇷 Leia em Português](README.pt-BR.md)

# Aliens versus Predator Gold — Nintendo Switch

Unofficial port (homebrew) of Rebellion's 1999 classic, revived for the Nintendo Switch with full video, music, sound, and optimizations custom-built for the console's hardware.

`DOWNLOAD` **`v0.1.0-beta`** &nbsp; `PLATFORM` **`NINTENDO SWITCH (ATMOSPHERE)`** &nbsp; `STATUS` **`BETA`**

→ **Download the latest version**

> Game data is **not** included. You need your own PC copy: Steam *Aliens versus Predator Classic 2000* or the Gold Edition on CD. The package includes a script that sets up the SD card from it.

*English summary at the end of this page.*

---

## What it is

*Aliens versus Predator Gold* (Rebellion / Fox Interactive, 1999) is the three-species FPS: Marine, Predator, and Alien. Rebellion released the source code for non-commercial use. It went through the Linux port from icculus.org and arrived on the Switch in 2019, courtesy of **M4xw**. That port compiled, but stayed frozen in time: no videos, no music, and 64-bit issues that only show up on real hardware.

This version picks up M4xw's work in 2026. The goal is for the game to run well, stably, and with the atmosphere of the movie, on a real Switch.

## Graphics: the atmosphere of 3dfx Voodoo cards

In 1999, playing AvP on a **3dfx Voodoo** card was the definitive experience: soft textures instead of blocky pixels, smoothed edges, dark corridors, and that glowing ball of red light pulsing around the alarm lamps. This port recreates that look using the Switch's hardware.

In **Audio/Visual Options** (in the main menu and pause menu), the player chooses the **Graphics Mode**:

* **Performance:** more stable frame rate, with 1.5× supersampling.
* **Voodoo 3 3000 Mode:** a tribute to the 3dfx Voodoo3 3000. It's the full visual package, slightly heavier on the GPU.

| Feature | What it does |
| :--- | :--- |
| **Native resolution** | 1280×720 in handheld mode and 1920×1080 docked. The old port started from upscaled 640×480. |
| **Supersampling** | Renders internally above screen resolution and downscales, smoothing edges like anti-aliasing. 1.5× in Performance, 2× in Voodoo 3 3000 Mode. |
| **Voodoo3 16-bit output** *(Voodoo 3 3000 Mode)* | The Voodoo3 rendered in 16-bit with dithering, and a video output filter blended neighboring pixels. The result was the soft, grainy image that 3dfx marketed as "22-bit". Here, the same process runs in a shader: RGB565 color with 4×4 Bayer dithering, 2×2 averaging, and a subtle vertical filter. |
| **Light halo (bloom)** *(Voodoo 3 3000 Mode)* | The bright part of the scene is copied into a very small image, blurred, and added back on top: a wide, soft glow—strong on red and green lights, medium on blue, and subtle on white. The HUD and menus are excluded and remain sharp. |
| **Light coronas** | The "balls" of light around the lamps, pulsing with their brightness, are back at full original strength. |
| **Trilinear filtering with mipmaps** | Distant textures without shimmering or "static", with smooth transitions between levels of detail. |
| **Per-pixel GPU fog** | Distant corridors gradually fade into darkness. Calculated in the shader with zero CPU cost, and toggleable. |
| **In-level monitor videos** | The video messages inside the levels play again, such as the commander's speech at the start of the Marine campaign, with audio that attenuates with distance. |

Fine-tuning without recompiling, via text files in `/switch/avp/` on the SD card:

* `halo.txt`: "intensity threshold", default `1.3 0.5`; `0` disables the halo.
* `voodoo.txt`: "16bit filter", default `1 0.12`; `0 0` disables both.

## Screenshots on Switch
