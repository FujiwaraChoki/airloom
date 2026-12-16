# Airloom

![An AirPods Max connection banner on a violet background](docs/airloom.png)

Airloom shows a short, top-center notification when AirPods connect to or disconnect from an Omarchy desktop. The overlay uses Wayland layer shell and leaves the active app in focus. [Watch the AirPods Pro and Max previews](docs/Airloom.mp4).

Launch **Airloom** from Super + Space. The panel lists paired and connected AirPods. Use **Bluetooth** to pair a new device in Omarchy. Click a model to preview its animation with sample data.

| Key | Action |
| --- | --- |
| 1, 2, 3 | Preview AirPods, AirPods Pro, or AirPods Max |
| Space | Replay the last preview |
| B | Open Omarchy Bluetooth settings |
| ? | Toggle shortcuts |
| Q or Esc | Close the panel or dismiss help |

Closing the panel leaves the background listener running. You can also use `airloom --preview pods`, `airloom --preview pro`, or `airloom --preview max` from a terminal.

## Bluetooth

The listener watches BlueZ on the system bus. It uses device names, aliases and known Apple product IDs. A fully renamed pair with no recognized ID can be identified by setting a local alias containing AirPods, AirPods Pro or AirPods Max. The panel waits for BlueZ if Bluetooth is unavailable. Run `omarchy bluetooth status` to check the adapter.

The ring shows the percentage reported by BlueZ Battery1. A checkmark means connected with no reading. A dash means disconnected. A drop from above 20% to 20% or lower triggers a low-battery banner. Airloom does not scan for nearby devices, change audio routing or implement Apple's private pairing and switching protocols.

## Build and install

Requires CMake, a C++17 toolchain, Qt 6 base, declarative, SVG, imageformats (WebP), Wayland, layer-shell-qt, Inter, D-Bus and BlueZ. Run from the project root on Omarchy with ~/.local/bin on the session PATH.

```sh
bin/test
cmake --install build --prefix ~/.local
systemctl --user daemon-reload
systemctl --user enable --now airloom.service
```

For app-specific blur, floating and animation rules, copy share/airloom.lua into ~/.config/hypr/ and load it once with `require("hypr.airloom")` at the end of hyprland.lua. Check with `hyprctl reload` and `hyprctl configerrors`. Restart the listener after updating the executable with `systemctl --user restart airloom.service`.

To remove Airloom, disable the service with `systemctl --user disable --now airloom.service`. Remove the require line before deleting the copied Lua file. Inspect build/install_manifest.txt and remove the listed files, then run `systemctl --user daemon-reload`.

## Development

The test suite runs Qt Quick offscreen and exercises BlueZ events on a private D-Bus. The checked-in turntables are original 3D renders. Run `art/render` with Blender 5 and ImageMagick to regenerate them. Add `--gpu` for OptiX. Run `art/preview` after building to record the overlay with FFmpeg into build/Airloom.mp4.

The banner layout takes inspiration from the [macOS Tahoe connection indicator](https://applech2.com/archives/20250919-macos-26-tahoe-new-volume-brightness-and-airpods-hud.html). The product table uses [documented community model IDs](https://github.com/bhemsen/PodBridge/issues/13) as an additional hint when BlueZ exposes matching identifiers.
