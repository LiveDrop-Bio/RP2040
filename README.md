## LiveDrop Modaflow prototype — SKR Pico 1.0

The prototype uses X, Y and Z for the dispensing stage and E0 (axis A) for
the Boxer 9QX pump. Homing runs Z first, then X and Y. The pump does not home.
GPIO16 (E0-STOP) triggers the shovel servo through macro 2, which the Modaflow
Qt application programs at runtime.

### Install the prototype settings

Use [dispenser-grbl.conf](dispenser-grbl.conf) with the four-axis firmware.
Flashing the UF2 and loading the controller settings are separate steps.

1. Close the Modaflow application. In a serial terminal, send `$I` and check for
   `[AXS:4:XYZA]` and `TMC=15`. Save the current `$$`, `$#` and `$N` reports.
2. On first setup, check `$22` in the `$$` report. If homing is disabled, send
   `$22=523` while the controller is idle and wait for `ok`. This enables homing
   without moving the stage. grblHAL requires it before Qt can enable soft
   limits with `$20=1`. Close the serial terminal.
3. Copy `dispenser-grbl.conf` to the Kria. Back up any existing profile, then
   run this command from the directory containing the new file.

   ```sh
   sudo install -D -m 0644 dispenser-grbl.conf /etc/modaflow/dispenser-grbl.conf
   ```

4. Keep clear of the shovel. The application extends it when connecting.
   Start Modaflow. Qt reads the controller settings, writes any differences
   and resets the controller if it made changes.
5. If the log shows `Configuration updated`, reconnect to refresh the travel
   limits. Confirm `Configuration already up to date` before operating the stage.
   If the file is missing, Qt keeps the existing settings. If a write fails,
   check the reported setting before retrying. Earlier writes may have succeeded.

### Verify the setup

With Qt closed, use `$$` and `M122` to check the stage and pump before motion.

| Axis | Steps per unit | Microsteps | Travel | Motor current |
| --- | ---: | ---: | ---: | ---: |
| X | 3200/mm | 32 | 150 mm | 500 mA |
| Y | 3200/mm | 32 | 120 mm | 500 mA |
| Z | 3200/mm | 32 | 95 mm | 500 mA |
| E0 (A) | 3200/rev | 16 | Continuous | 600 mA |

### Control the pump

E0 is reserved for the Stepper Spindle. After loading the profile, restart
the controller and verify `$103=3200` (steps/rev), `$113=500` (rpm),
`$123=1` (rev/s²) and `$677=0` (dedicated spindle, units in revolutions).
`$37=8` keeps only the pump motor enabled at rest to hold the rollers in place.
Qt manages the shovel macro (`$491`) separately.

Send `M101 P<rpm>` on its own line. Use signed speeds from −500 to 500.
For example, `M101 P150` starts or changes speed, `M101 P-150` reverses
after deceleration, and `M101 P0` cancels a pending reversal and ramps to a stop.
An `ok` acknowledges the request. It does not confirm shaft speed or standstill.

During ordinary XYZ moves (`G0`/`G1`), M101 runs as soon as the parser reaches it.
Keep the command queue short. grblHAL rejects regular G-code during a `$J=` jog,
including `M101 P0`. Use M101 exclusively for E0 and stop the pump before jogging.

---

## RP2040 Driver

A grblHAL driver for the Raspberry Pi Pico RP2040 processor on a [Pi Pico or Pi Pico W board](https://www.raspberrypi.org/products/raspberry-pi-pico/).

This driver can be built with the [Web Builder](https://svn.io-engineering.com:8443/?driver=RP2040&board=PicoCNC).

__Important__ download information can be found [here](https://github.com/grblHAL/core/wiki/Compiling-grblHAL).  
The project has been updated to/now uses [SDK version 2.1.1](https://github.com/raspberrypi/pico-sdk/releases).

The default build environment is Visual Studio Code, it is surprisingly easy to set up on Raspberry Pi - see the [Getting started](https://datasheets.raspberrypi.org/pico/getting-started-with-pico.pdf) documentation for how to for this and other platforms.

> [!NOTE]
> The RP2350B_5X board uses a RP2350B processor, to build the firmware with Visual Studio Code choose the _pimoroni_pga2350_ board.
For other boards choose the _pico_, _pico\_w_, _pico2_ or _pico2\_w_ board that matches the processor or Pico board used.  
The board is selected in the lower right corner of the UI.

---
2025-12-31
