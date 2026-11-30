# LED-Wiz / DOF and multiple boards

Enable LED-Wiz under Global devices & bus below Controller and assign a unique LED-Wiz ID (1–16) per board. D22–D53 correspond to channels 1–32 by default. V2.6 permits remapping to available GPIO without changing the logical channels or DOF device ID. Channels set to input ignore output traffic. Save & Verify, power cycle and reconnect. Input-only mode enumerates FAFA:0147; LED-Wiz modes use FAFA:00F0–00FF. Windows DOF configuration should use the corresponding LED-Wiz device number and channel map. Linux LEDSpicer uses the matching boardId. RGB lamps are three individual channels grouped by the host, not the WebUI.

Stop DOF/LEDSpicer before arming output tests. Test only dummy LEDs first. Use Stop All, and disconnect output power for electrical work; host traffic may reassert outputs. DOF integration varies by VPX build and OS; verify actual installed software, not merely USB enumeration.

Add each controller in the browser and identify via RX LED. Use independent board names and unique LED-Wiz IDs. Cabinet backup stages matching hardware drafts; save each board separately. Joystick mappings are host-specific; identical product names do not imply identical OS controller indices. Use the simulator to explore two-board management without hardware. Night mode remains per board, not cabinet-wide. See [multi-board guide](MULTIBOARD.md).
