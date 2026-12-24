# Jetson Recovery TCU Tools for macOS

Small, native ARM64/macOS helpers for receiving and deliberately transmitting
NVIDIA Tegra Combined UART (TCU) traffic through a Jetson debug USB serial
interface. They were created for diagnostics, not flashing or provisioning
but it should be possible to add that functionality.

## Build

On Apple Silicon macOS with Xcode Command Line Tools:

```sh
mkdir -p build
clang -Wall -Wextra -Werror -O2 tools/tcu_rx_demux_macos.c -o build/tcu_rx_demux_macos
clang -Wall -Wextra -Werror -O2 tools/tcu_tx_once_macos.c -o build/tcu_tx_once_macos
```

## Passive capture

`tcu_rx_demux_macos` opens its serial device `O_RDONLY`. It has no transmit
path and does not send the reset sequence used by NVIDIA's full muxer. It
captures the raw stream plus one log file per observed TCU selector.

```sh
./build/tcu_rx_demux_macos /dev/cu.usbmodemTOPO8322C7E62 diagnostics/capture
```

The tool sets the host serial line settings to 115200 8N1; it does not write
console bytes to the Jetson.

## Explicit transmit

`tcu_tx_once_macos` sends exactly one framed command to an explicitly supplied
TCU selector. It does not send a TCU reset sequence, but it *does* transmit the
specified command to the target. Use it only when a target-side action has been
reviewed and approved.

```sh
./build/tcu_tx_once_macos /dev/cu.usbmodemTOPO8322C7E62 e1 'command text'
```

TCU selector assignments are firmware-specific. Confirm the console selector
from a capture before transmitting. Keep a passive capture running while using
the transmit helper.

## Scope and safety

These tools do not flash, erase, format, modify firmware, or alter target
storage on their own. Any target-side command can change system state; inspect
and approve every command before sending it.

Licensed under Apache-2.0. See [LICENSE](LICENSE).
