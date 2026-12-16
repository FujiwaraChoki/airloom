# Airloom 0.2.0

16 December 2026 · Connection management for Omarchy

- Find, pair, trust and connect AirPods from the Airloom panel. Remove a saved pairing with confirmation.
- Pick one pair for optional reconnection at login, on wake and after link timeouts.
- Switch playback to newly connected AirPods by default. Restore the previous output on disconnect when available. Choose manual switching in the panel.
- Open the background service's panel from the launcher. Closing it keeps the service running.

Playback uses PipeWire, WirePlumber and the PulseAudio interface provided by pipewire-pulse and libpulse. Restart the user service after upgrading.

Tested on Hyprland with a simulated BlueZ controller and an isolated PipeWire session. A physical Bluetooth controller was unavailable for headset testing. The launch film uses simulated events and battery readings.

# Airloom 0.1.0

16 December 2026 · First release for Omarchy on Hyprland

Airloom shows a top-center banner when AirPods connect or disconnect. The banner follows the active monitor, leaves keyboard focus alone and disappears automatically.

- Original rotating models for AirPods, AirPods Pro and AirPods Max.
- A battery ring when BlueZ reports a percentage, plus an alert when it falls from above 20% to 20% or lower.
- A launcher panel to reconnect paired headphones, disconnect them or open Bluetooth settings.
- A background service that resumes listening when BlueZ restarts.
- English, German, Danish and Arabic interfaces with live Omarchy theme and language changes.

## Compatibility

The x86-64 package targets up-to-date Omarchy installations with Qt 6, layer-shell-qt and BlueZ. Pair devices in the Omarchy Bluetooth panel. Airloom uses one battery reading per device. Reading availability depends on the device and Bluetooth stack. It does not provide separate earbud or case levels, automatic switching between Apple devices or noise-control settings.

## Verification

Tested on Hyprland with the Qt Quick interface and simulated BlueZ devices on a private D-Bus. No Bluetooth controller was available for the physical headset check. The film uses sample readings and connection events.

## License

Airloom is released under the MIT License. The project is independent of Apple and Omarchy.
