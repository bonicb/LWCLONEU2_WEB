# Multiple controllers

Add each board using WebHID and select it in the controller dropdown. Identify via the RX LED. Each hardware identity is independent of the USB product name and LED-Wiz ID. Assign distinct LED-Wiz IDs 1–16 to enabled boards. If hardware identity conflicts occur, disconnect and investigate rather than writing settings. USBasp chip erase can destroy fallback identity and saved name; back up settings and verify identity after flashing.

Draft settings and monitoring are independent per board. A cabinet backup stages only matching identities; save each board separately. For deliberate replacement use an individual JSON backup. The simulator has two virtual boards with isolated settings. Night mode is per board only.

Linux: `lsusb -d fafa:`, `ls -l /dev/input/by-id/`, `evtest` and `udevadm info --query=property --name=/dev/input/eventX` help identify the device. Windows: use `joy.cpl` and physical controls to identify each instance. Host numbering can change after reconnection, USB PID changes or port swaps; use stable mappings where supported by the emulator. One joystick per board; no XInput. See [DOF](DOF.md) and [release gates](RELEASE-CHECKLIST.md).
