# Airloom

![Airloom showing a connection and battery reading for AirPods Max](docs/airloom.png)

Pair AirPods, AirPods Pro and AirPods Max on Omarchy. Airloom can reconnect your preferred pair and move playback to it. A rotating banner shows connection and battery status without taking keyboard focus.

[Watch the 24-second launch film](docs/Airloom-Launch.mp4) · [Release notes](CHANGELOG.md) · [MIT license](LICENSE)

## Install on Omarchy

Choose one installation method. A local installation under `~/.local` takes precedence over the system package.

**Arch package, x86-64** — Download the package and SHA256SUMS from the same release. In the download directory, check that the package line reports OK before installing.

```sh
sha256sum --check --ignore-missing SHA256SUMS
sudo pacman -U ./airloom-0.2.0-1-x86_64.pkg.tar.zst
```

**From source** — Run the following from the project directory. The app uses the system Qt 6, Wayland layer shell, BlueZ and Inter. The model frames are bundled.

```sh
omarchy pkg add base-devel cmake dbus bluez libpulse pipewire-pulse wireplumber qt6-base qt6-declarative qt6-svg qt6-imageformats qt6-wayland layer-shell-qt inter-font
bin/test
cmake --install build --prefix "$HOME/.local"
```

**Start Airloom** — Run once after either installation. The connection manager starts at subsequent graphical logins.

```sh
systemctl --user daemon-reload
systemctl --user enable --now airloom.service
```

For the optional background blur and floating panel, copy `/usr/share/airloom/airloom.lua` (package) or `~/.local/share/airloom/airloom.lua` (local install) to `~/.config/hypr/airloom.lua`. Add `require("hypr.airloom")` once at the end of `~/.config/hypr/hyprland.lua`. Run `hyprctl reload` and check `hyprctl configerrors`. These rules affect only Airloom.

## Use Airloom

1. Press **Super + Space**, open **Airloom** and choose **Add AirPods**. If Bluetooth is off, choose **Turn on Bluetooth** first.
2. Put your headphones in pairing mode until the light flashes white. Airloom searches for 25 seconds. Select **Pair** next to your device. Airloom pairs, trusts and connects it through BlueZ.
3. Choose **Auto-connect** if you want Airloom to reconnect this pair. You can close the panel and leave the service running.

<img src="docs/connection.png" width="492" alt="Airloom with a saved pair of AirPods and the playback and reconnection controls">

Already paired headphones appear automatically. Use **Connect** or **Disconnect** to control the link. **Forget** asks for confirmation before removing the system pairing.

### Reconnection and sound

**Auto-connect** is optional for one pair. Airloom tries on login, wake, Bluetooth startup, and when BlueZ reports the preferred device again or a link timeout. It tries up to three times per event. It leaves another connected pair alone. A manual disconnect pauses Airloom's retries until reconnection or a service restart.

**Switch audio on connection** is on by default. On a new connection, Airloom waits up to 15 seconds for the matching PipeWire output and moves playback from the previous default. Apps playing through other outputs and the microphone keep their settings. On disconnect Airloom restores the previous output if it is available and you haven't switched away. Turn the option off to choose **Use for audio** manually.

### Shortcuts

| Key | Action |
| --- | --- |
| A | Start or stop discovery when Bluetooth is ready |
| P | Toggle the preview gallery |
| 1, 2, 3 | Preview AirPods, AirPods Pro, or AirPods Max with sample data |
| Space | Replay the last preview |
| B | Open Bluetooth settings |
| ? | Toggle shortcuts |
| Q | Close the panel |
| Esc | Cancel confirmation, dismiss help, stop discovery or close the panel |

To preview from a terminal, use `airloom --preview pods`, `airloom --preview pro`, or `airloom --preview max`.

## Bluetooth and battery readings

Airloom listens to BlueZ on the system bus. It recognizes names, aliases and known Apple product IDs. If a renamed pair is missing, assign a local alias containing AirPods, AirPods Pro or AirPods Max. Run `omarchy bluetooth status` to check for an adapter. Airloom waits for BlueZ when Bluetooth is unavailable.

The ring shows the percentage reported by BlueZ Battery1. A checkmark means connected with no reading. A dash means disconnected. A drop from above 20% to 20% or lower triggers a low-battery alert. Separate case and earbud readings, iCloud switching, ear detection and noise controls are unsupported.

Discovery runs only when requested. Airloom saves the playback preference and preferred BlueZ device path, which includes its Bluetooth address, in `~/.config/airloom/settings.ini`. BlueZ stores pairing keys. Airloom sends no telemetry.

## Updates and removal

After upgrading, run `systemctl --user daemon-reload` and `systemctl --user restart airloom.service`. Check the service with `systemctl --user status airloom.service`.

To remove Airloom, run `systemctl --user disable --now airloom.service`. If you installed the optional rules, remove the require line before deleting the Lua file. For the package, use `sudo pacman -R airloom`. For a local build, review `build/install_manifest.txt` from that installation and remove only those files. Finish with `systemctl --user daemon-reload`.

## Development

`bin/test` runs the Qt Quick tests offscreen and exercises pairing on a private D-Bus with simulated BlueZ devices. Audio tests use a local substitute for `pactl`. The checked-in turntables are original Blender renders. Run `art/render` with Blender 5 and ImageMagick to regenerate them. Run `art/launch` from the project root to rebuild the launch film with Blender, FFmpeg, Python and NumPy. Pass `--gpu` for OptiX. The output is `build/Airloom-Launch.mp4`. Simulated device events and battery data drive the real interface in the film.

## Credits and license

[MIT](LICENSE) covers Airloom, its original artwork, launch film and synthesized score. Starter files from the Omarchy app templates (Omacut, Monologue and the other Omarchy apps) are copyright David Heinemeier Hansson under the same license. AirPods and AirPods Max are trademarks of Apple Inc. Airloom is an independent project.

The banner layout takes inspiration from the [macOS Tahoe connection indicator](https://applech2.com/archives/20250919-macos-26-tahoe-new-volume-brightness-and-airpods-hud.html). The product table uses [community model IDs](https://github.com/bhemsen/PodBridge/issues/13) as an additional hint when BlueZ exposes matching identifiers.
