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
TCU selector. It can also explicitly synchronize TCU framing with a NUL plus
`FF FD` transport-reset sequence; that does not reboot the target or modify its
storage. Both modes transmit target-facing bytes, so use them only when the
action has been reviewed and approved.

```sh
./build/tcu_tx_once_macos /dev/cu.usbmodemTOPO8322C7E62 e1 'command text'

# Explicitly resynchronize TCU framing only.
./build/tcu_tx_once_macos /dev/cu.usbmodemTOPO8322C7E62 reset
```

TCU selector assignments are firmware-specific. Confirm the console selector
from a capture before transmitting. Keep a passive capture running while using
the transmit helper.

## Scope and safety

These tools do not flash, erase, format, modify firmware, or alter target
storage on their own. Any target-side command can change system state; inspect
and approve every command before sending it.

Licensed under Apache-2.0. See [LICENSE](LICENSE).
