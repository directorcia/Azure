# Hiwonder MaxArm

PlatformIO firmware for the Hiwonder (LewanSoul) MaxArm. An ESP32 on the controller board serves a browser page for the three bus servos, the PWM tool servo on port 1, and the suction cup. The arm does not move on startup.

Open this folder in PlatformIO (it contains `platformio.ini`).

## Hardware

- Hiwonder MaxArm controller: ESP32 (`espressif32` / `esp32dev`, Arduino core 2.x)
- Three bus servos. Serial is GPIO 35 (RX) and GPIO 12 (TX), with direction pins GPIO 13 and GPIO 14
- PWM tool servo on port 1, GPIO 15
- Suction pump on GPIO 21 and GPIO 19, vent valve on GPIO 18 and GPIO 5
- The MaxArm actuator supply for the servos and pump. USB is for programming and the serial log

Pin assignments, PWM port, and the manufacturer's servo notes follow the [Hiwonder MaxArm hardware guide](https://wiki.hiwonder.com/projects/MaxArm/en/latest/docs/5.Hardware_Basic_Learnig_formatted.html). Pump, valve, and release timing follow Hiwonder's [suction example](https://github.com/Hiwonder/MaxArm/tree/main/Arduino/hardware_basics/%E6%8E%A7%E5%88%B6%E6%B0%94%E6%B3%B5/Nozzle_Control).

Disconnect the actuator power adapter and secure the arm before uploading or changing wiring. ESP32 reset and boot can affect GPIO pins. Uploading replaces the board's existing firmware. This sketch does not restore the original MaxArm software.

## Setup

From this directory:

```bash
cp include/wifi_secrets_example.h include/wifi_secrets.h
```

Edit the copy. `wifi_secrets.h` defines `wifi_secrets::ssid` and `wifi_secrets::password` (2.4 GHz network). `src/main.cpp` includes that header, so the copy has to exist before the project will compile. The placeholders in the example are not a real network.

`include/wifi_secrets.h` is listed in `.gitignore`. Do not commit it. After you fill it in, the compiled binary contains those credentials, so keep firmware binaries private too.

```bash
pio run -e maxarm
pio run -e maxarm -t upload
pio device monitor -b 115200
```

The serial monitor prints the controller's address after Wi-Fi connects. Open that address in a browser on the same network.

The site has no login, and HTTP commands are not encrypted. Anyone who can reach it can control the arm. Use only a trusted, isolated local network and do not expose the controller to the internet.

## Control and reach

Secure the arm, clear its workspace, and keep hands and objects away. Reconnect the specified actuator power supply only when ready. Each bus-servo button reads the current position and requests a 20-unit step over two seconds. The **Hold -/+** buttons jog at approximately 200 bus-servo units per second, or 200 microseconds per second for the enabled PWM tool servo. Release the button to stop. If hold messages stop arriving, the controller stops the jog; bus-servo commands are limited to short segments.

Hiwonder specifies a 0-1000 command range for the bus servos; its MaxArm example adds servo 2 <= 700 and servo 3 >= 470, but no additional limit for servo 1. The software additionally uses the user-selected servo 2 minimum of 200 and servo 3 minimum of 490, neither of which is a verified manufacturer limit. Servo 3's minimum was raised after repeated failure to reach 470. Software ranges are therefore servo 1: 0-1000, servo 2: 200-700 and servo 3: 490-1000 (defined as `kinematics::kServo*Min/Max/Mid` constants in `src/kinematics.h`, along with the coupled S3 grid maxima and sampled XYZ bounds from the verified 27-point run). They cannot prevent collisions or prove that the whole path is safe. Observe the arm continuously and stop before it reaches a mechanical limit.

**Read stored servo limits** queries the three servos without commanding movement. An unavailable reading means the response failed validation or timed out. Stored electronic limits are separate from the software ranges and do not establish safe mechanical travel.

**Home** moves the three bus servos in order to the software-range midpoints 500, 450 and 745, using short segments and position feedback. It also permits recovery from a readable position outside the software range: intermediate recovery commands can be outside that range but always move toward the midpoint. Check the entire path before starting. The movement stops on invalid feedback, loss of Wi-Fi or the page heartbeat, or the stop button; these are not emergency stops. The PWM tool servo and suction are unchanged. Home does not move on startup.

The XYZ form accepts millimetres in the Hiwonder coordinate system and checks the inverse-kinematics solution against the joint limits. Use **Preview servo targets** to inspect the calculated positions without moving. The theoretical maximum radial reach is 291.34 mm and Z is limited to 255 mm; joint limits, pose and obstacles reduce the usable range. The commanded motion is a joint-space move, not a straight Cartesian path. Check the entire path and clearance before moving; numerical limits do not prevent collisions.

## Automatic patterns

Select **Small joint sweep** or **Extreme joint grid** and start the pattern. The small sweep moves each bus servo 20 units either side of its initial position, clipped to the limits, then returns it to its starting position. The extreme grid visits 27 reachable combinations across the three base angles (S1: 0/500/1000) and three shoulder positions (S2: 200/450/700), with coupled forearm (S3) ranges so the parallel linkage stays within its kinematic model and above z = 10 mm: S2 = 200 uses S3 490/610/730, S2 = 450 uses 490/655/820, and S2 = 700 uses 490/530/570. That is 27 points; the page lists them and shows the current target and the number reached. After the last point, the pattern reverses through the grid, repeating until stopped. Transitions move one joint at a time, decreasing S3 before lowering S2 so intermediate poses stay clear. Feedback within 12 units of each target is considered reached. Neither pattern moves the PWM servo or suction cup.

Automatic patterns and Home command at most 50 position units per second: a 40-unit segment takes 800 ms, with a minimum segment duration of 100 ms. Manual jogging remains approximately 200 units per second. The page reports the pattern speed and active segment duration. Pattern feedback accepts up to 12 units outside a software boundary to allow normal position error (for example, 199 when servo 2 targets 200). Commanded positions remain inside the software ranges. Invalid protocol readings and larger boundary errors still stop the pattern. A segment that has not reached its target is allowed up to 800 ms after its commanded duration to settle; no new movement is sent during that wait. A persistent target error still stops the pattern rather than forcing or skipping a blocked joint.

The extreme sweep can collide with the arm or surroundings. Supervise it continuously, clear every path, and keep the physical power switch within reach. The controller sends short segments and stops if the page closes, becomes hidden, the heartbeat expires, Wi-Fi disconnects, or feedback is invalid. These safeguards cannot guarantee a safe stop or prevent collisions.

The servo debug panel shows current feedback, the active pattern target, completed grid points and confirmed movement segments. The most recent pattern failure includes the servo, target, progress and available feedback at the time of failure. A dash means a reading was unavailable or not taken. The failure snapshot is replaced by the next pattern failure and is lost on controller reset; it remains visible after a stop or another movement.

A numbered 1-27 table beside the pattern controls reports each point's target, Moving/Reached/Failed/Stopped state, attempts, confirmed visits and last feedback. Point approach, completion and failure are also printed to serial. The table survives Home and other movements, but resets on a new extreme run or controller reset. The distinct-points count identifies how many of the 27 positions have actually been confirmed, rather than counting feedback samples.

The page displays estimated XYZ bounds from sampled joint feedback during the pattern, using the Hiwonder geometry. Samples outside the model are counted separately. These are estimates rather than physical measurements: the grid only samples three positions per joint and does not map the complete physical workspace. Some combinations may lie outside the model or be mechanically unsafe. Results last until the next pattern or reset.

The tool servo on PWM port 1 has no position feedback. Its first enable immediately applies the selected pulse and can cause a jump; check clearance before enabling it. Subsequent 50-microsecond steps move over two seconds. The displayed PWM pulse is the commanded value, not a measurement.

For the suction cup, **Start suction** runs the pump and **Release object** turns it off and opens the vent valve for 500 ms. The displayed state is commanded, not a pressure or grip measurement. Keep objects low and away from people; release, reset or power loss can drop an object. The pump remains on when Wi-Fi disconnects, so do not leave it running unattended. The movement stop button does not release suction.

Use the page to record a manually measured reach and the current three bus servo readings. The largest saved measurement is stored in that browser only; the page does not calculate reach or automatically find mechanical limits.

The page's stop button sends a bus stop command or holds the last PWM pulse, and Wi-Fi disconnection stops an active commanded movement. These are not emergency stops and cannot guarantee that a servo received the command. Switch off actuator power if the arm behaves unexpectedly.

## Source revision

Firmware behaviour matches source revision `4e0c228e9ff4d670ebbd66bb85b48e0dadd24413`.

The published tree differs from that source only so local settings stay off this repository:

- Wi-Fi credentials in the source were already the placeholders in `include/wifi_secrets_example.h`. No network name or password was in the firmware files. This copy adds a short comment to that template and lists `include/wifi_secrets.h` in `.gitignore`. The source ignore file did not name that header.
- Build commands in this README use a shell snippet. The sketch, kinematics, control page, and limit checks are unchanged.
