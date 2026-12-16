# Airloom

![Airloom showing a connection and battery reading for AirPods Max](docs/airloom.png)

Airloom brings AirPods connection alerts to Omarchy. A small banner drops from the top of the active monitor and disappears without taking keyboard focus.

[Watch the 24-second launch film](docs/Airloom-Launch.mp4) · [Release notes](CHANGELOG.md) · [MIT license](LICENSE)

## Install on Omarchy

Choose one installation method. A local installation under `~/.local` takes precedence over the system package.

**Arch package, x86-64** — Download the package and SHA256SUMS from the same release. In the download directory, check that the package line reports OK before installing.

```sh
sha256sum --check --ignore-missing SHA256SUMS
sudo pacman -U ./airloom-0.1.0-1-x86_64.pkg.tar.zst
```

**From source** — Run the following from the project directory. The app uses the system Qt 6, Wayland layer shell, BlueZ and Inter. The model frames are bundled.

```sh
omarchy pkg add base-devel cmake dbus bluez qt6-base qt6-declarative qt6-svg qt6-imageformats qt6-wayland layer-shell-qt inter-font
bin/test
cmake --install build --prefix "$HOME/.local"
```

**Start notifications** — Run once after either installation. The listener starts automatically at subsequent graphical logins.

```sh
systemctl --user daemon-reload
systemctl --user enable --now airloom.service
```

For the optional background blur and floating panel, copy `/usr/share/airloom/airloom.lua` (package) or `~/.local/share/airloom/airloom.lua` (local install) to `~/.config/hypr/airloom.lua`. Add `require("hypr.airloom")` once at the end of `~/.config/hypr/hyprland.lua`. Run `hyprctl reload` and check `hyprctl configerrors`. These rules affect only Airloom.

## Use Airloom

Open **Super + Space**, type **Airloom**, and press Enter. Choose **Bluetooth** to pair headphones in Omarchy. Paired AirPods appear in the panel with a Connect or Disconnect button. Closing the panel leaves the listener running.

| Key | Action |
| --- | --- |
| 1, 2, 3 | Preview AirPods, AirPods Pro, or AirPods Max with sample data |
| Space | Replay the last preview |
| B | Open Bluetooth settings |
| ? | Toggle shortcuts |
| Q | Close the panel |
| Esc | Dismiss help or close the panel |

To preview from a terminal, use `airloom --preview pods`, `airloom --preview pro`, or `airloom --preview max`.

## Bluetooth and battery readings

Airloom listens to BlueZ on the system bus. It recognizes names, aliases and known Apple product IDs. If a renamed pair is missing, assign a local alias containing AirPods, AirPods Pro or AirPods Max. Run `omarchy bluetooth status` to check for an adapter. Airloom waits for BlueZ when Bluetooth is unavailable.

The ring shows the percentage reported by BlueZ Battery1. A checkmark means connected with no reading. A dash means disconnected. A drop from above 20% to 20% or lower triggers a low-battery alert. Airloom does not scan for nearby devices, store device history, change audio routing or implement Apple's private pairing and switching protocols.

## Updates and removal

After upgrading, run `systemctl --user daemon-reload` and `systemctl --user restart airloom.service`. Check the listener with `systemctl --user status airloom.service`.

To remove Airloom, run `systemctl --user disable --now airloom.service`. If you installed the optional rules, remove the require line before deleting the Lua file. For the package, use `sudo pacman -R airloom`. For a local build, review `build/install_manifest.txt` from that installation and remove only those files. Finish with `systemctl --user daemon-reload`.

## Development

`bin/test` runs the Qt Quick tests offscreen and simulates BlueZ events on a private D-Bus. The checked-in turntables are original Blender renders. Run `art/render` with Blender 5 and ImageMagick to regenerate them. Run `art/launch` from the project root to rebuild the launch film with Blender, FFmpeg, Python and NumPy. Pass `--gpu` for OptiX. The output is `build/Airloom-Launch.mp4`. Simulated device events and battery data drive the real interface in the film.

## Credits and license

[MIT](LICENSE) covers Airloom, its original artwork, launch film and synthesized score. Starter files from the Omarchy app templates (Omacut, Monologue and the other Omarchy apps) are copyright David Heinemeier Hansson under the same license. AirPods and AirPods Max are trademarks of Apple Inc. Airloom is an independent project.

The banner layout takes inspiration from the [macOS Tahoe connection indicator](https://applech2.com/archives/20250919-macos-26-tahoe-new-volume-brightness-and-airpods-hud.html). The product table uses [community model IDs](https://github.com/bhemsen/PodBridge/issues/13) as an additional hint when BlueZ exposes matching identifiers.
