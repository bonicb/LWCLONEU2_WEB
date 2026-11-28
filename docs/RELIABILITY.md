# Reliability and recovery controls

In Diagnostics → Reliability & diagnostics, Disable outputs sets a persistent maintenance inhibit on the selected board. Resume explicitly; chip erase can clear the inhibit. Never substitute it for physical load isolation. Diagnostic counters include reset causes, UART errors/drops, link losses, generation/schema and mask sync; counters are per boot. The native and browser link probes are read-only.

Restore previous saved config publishes the previous valid EEPROM slot as a newer generation when available; it is not the browser undo stack. Review LED-Wiz ID and power cycle after descriptor changes. The Mega configuration is authoritative; the USB MCU maintains a recoverable descriptor cache. There is no atomic transaction across both chips. Incompatible firmware or pending descriptor mismatch inhibits operation until resolved.

Output tests require fresh arming and clean saved settings, and use the active output policy. The firmware arm is single-use and expires; test pulses are bounded. Stop All clears requests but new host traffic can reassert them. Disconnect cabinet output power and use external fail-safe driver bias and a physical cutoff. See [bench tests](BENCH-TEST.md), [recovery](RECOVERY.md) and [protocol](PROTOCOL.md).
