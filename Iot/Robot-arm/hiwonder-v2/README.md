# Hiwonder MaxArm (v2)

PlatformIO firmware for the Hiwonder (LewanSoul) MaxArm. An ESP32 on the controller board serves a browser page for the three bus servos, the PWM tool servo on port 1, and the suction cup. The arm does not move on startup.

This directory is the later export of project 48 from `directorcia/iot-projects` `main`, source revision `1cbe15d933bb0c34ffb9febe1907b804eb3f4499` (8 December 2026). The earlier publication stays in [`../hiwonder/`](../hiwonder/README.md) for reference. Firmware behaviour below is this v2 tree.

Open this folder in PlatformIO (it contains `platformio.ini`). It is a separate project from v1.

## Hardware

- Hiwonder MaxArm controller: ESP32 (`espressif32` / `esp32dev`, Arduino core 2.x)
- Three bus servos. Serial is GPIO 35 (RX) and GPIO 12 (TX), with direction pins GPIO 13 and GPIO 14
- PWM tool servo on port 1, GPIO 15
- Suction pump on GPIO 21 and GPIO 19, vent valve on GPIO 18 and GPIO 5
- The MaxArm actuator supply for the servos and pump. USB is for programming and the serial log

Pin assignments, PWM port, and the manufacturer's servo notes follow the [Hiwonder MaxArm hardware guide](https://wiki.hiwonder.com/projects/MaxArm/en/latest/docs/5.Hardware_Basic_Learnig_formatted.html). Pump, valve, and release timing follow Hiwonder's [suction example](https://github.com/Hiwonder/MaxArm/tree/main/Arduino/hardware_basics/%E6%8E%A7%E5%88%B6%E6%B0%94%E6%B3%B5/Nozzle_Control).

Disconnect the actuator power adapter and secure the arm before uploading or changing wiring. ESP32 reset and boot can affect GPIO pins. Uploading replaces the board's existing firmware. This sketch does not restore the original MaxArm software.

## How it works

`src/main.cpp` joins Wi-Fi, then serves one page embedded in `src/control_page.h`. The browser calls a small JSON API on the controller. There is no login.

Bus servos sit on a half-duplex serial link. Before a move, the firmware reads the three positions, checks them in `src/kinematics.h`, and sends a timed position packet. Manual steps, jogging, Home, automatic patterns, XYZ moves, and the checkers board tests all go through that path. Patterns and board tests keep moving only while the open page renews a 1.5 second lease. If the lease expires, the page is hidden, Wi-Fi drops, or a reading fails its check, the firmware sends a stop and records why. That stop is not an emergency stop and does not prove a servo received it. Switch off actuator power if the arm behaves unexpectedly.

The suction pump is separate. The movement stop does not release it, and the pump stays on if Wi-Fi disconnects.

Software command ranges, from `kinematics::kServo*Min/Max/Mid`, are servo 1: 0–1000, servo 2: 200–700, and servo 3: 490–1000. Hiwonder's own notes use 0–1000, with an example limit of servo 2 ≤ 700 and servo 3 ≥ 470. Servo 2's minimum of 200 was selected for this arm. Servo 3's minimum was raised after it repeatedly failed to reach 470. Feedback may sit up to 12 units outside those command ranges (`kFeedbackTolerance`); a command is still clamped inside the range. The ranges do not prevent collisions.

## Setup

From this directory:

```bash
cp include/wifi_secrets_example.h include/wifi_secrets.h
```

Edit the copy. `wifi_secrets.h` defines `wifi_secrets::ssid` and `wifi_secrets::password` for a 2.4 GHz network. `src/main.cpp` includes that header, so the copy has to exist before the project will compile. The placeholders in the example are not a real network.

`include/wifi_secrets.h` is listed in `.gitignore`. Do not commit it. After you fill it in, the compiled binary contains those credentials, so keep firmware binaries private too.

```bash
pio run -e maxarm
pio run -e maxarm -t upload
pio device monitor -b 115200
```

The serial monitor prints the controller's address after Wi-Fi connects. Open that address in a browser on the same network.

The site has no login, and HTTP commands are not encrypted. Anyone who can reach it can control the arm. Use only a trusted, isolated local network and do not expose the controller to the internet.

`test/pattern_limits.cpp` is a set of compile-time checks on the feedback tolerance and the extreme-grid limits. `pio run` builds `src/` only, so those checks are not part of the firmware image.

## Control and reach

Secure the arm, clear its workspace, and keep hands and objects away. Reconnect the specified actuator power supply only when ready. Each bus-servo button reads the current position and requests a 20-unit step over two seconds. The **Hold -/+** buttons jog at approximately 200 bus-servo units per second, or 200 microseconds per second for the enabled PWM tool servo. Release the button to stop. If hold messages stop arriving, the controller stops the jog. Bus-servo jog commands are limited to short segments.

**Read stored servo limits** queries the three servos without commanding movement. An unavailable reading means the response failed validation or timed out. Stored electronic limits are separate from the software ranges and do not establish safe mechanical travel.

**Home** moves the three bus servos in order to the software-range midpoints 500, 450 and 745, using short segments and position feedback. It also permits recovery from a readable position outside the software range: intermediate recovery commands can be outside that range but always move toward the midpoint. Check the entire path before starting. The movement stops on invalid feedback, loss of Wi-Fi or the page heartbeat, or the stop button. The PWM tool servo and suction are unchanged. Home does not move on startup.

The XYZ form accepts millimetres in the Hiwonder coordinate system and checks the inverse-kinematics solution against the joint limits. Use **Preview servo targets** to inspect the calculated positions without moving. The theoretical maximum radial reach is 291.34 mm and Z is limited to 255 mm; joint limits, pose and obstacles reduce the usable range. The commanded motion is a joint-space move, not a straight Cartesian path. Check the entire path and clearance before moving.

XYZ moves, including board corner and square visits, accept starting feedback up to 12 units outside a software limit. Commanded targets stay inside the strict software ranges. Unavailable feedback, or a reading more than 12 units outside a limit, prevents movement. After the commanded duration, a valid reading that is not yet within 12 units of the target may settle for up to 800 ms. No further move is sent during that wait. A persistent miss names the servo, the target, and the feedback, then stops.

## Checkers board calibration

The control page can step an 8 by 8 board, 180 by 180 mm, one square at a time. That is the same nominal board size as the tic-tac-toe board in [`../Tic-tac-toe/`](../Tic-tac-toe/README.md). Fix the board and arm in place and keep the tool unchanged. Label columns A to H the same way on every row. Row 1 is nearest the arm. Each square is 22.5 mm wide.

Record corners from the arm, or type them. **Save A1**, **Save H1**, **Save A8** and **Save H8** take X, Y and Z in millimetres in the same frame as the displayed estimates. Saving previews reachability and does not move the arm. An invalid or unreachable entry leaves the saved corner unchanged. Editing a field does nothing until that row's Save button is used. A live recording fills the matching fields.

1. With the servos, put the tool above the centre of A1 at a safe hover height. Wait until motion stops, then select **Record A1**. Recording accepts feedback up to 12 units outside a software limit and estimates that reading at the nearest permitted position (S2 = 199 is estimated at 200). Command limits are unchanged. A missing reading, or a larger boundary error, is rejected.
2. Repeat at H1, A8 and H8, at the same hover height. Each recording uses live feedback and the forward model, not a measured tool tip. **Move to A1**, **Move to H1**, **Move to A8** or **Move to H8** repeats that recorded hover so you can check it, including before all four corners exist and before the 64-square check. Inspect the whole path first. A corner visit does not advance the square count.
3. **Hover Z offset (mm)** adds 0 to 80 mm to Z for the square check, the square steps, and the path tests. Saved corner coordinates stay as recorded. Raising Z by 25 to 30 mm keeps near-row squares clear of servo 3's physical folding region near 925, and gives far-row squares more margin above servo 2's lower limit of 200.
4. **Check all 64 square centres** interpolates the corners, plus any hover offset, and previews each target without moving. It lists rejected squares and notes any square that needs S3 > 920. The four corner-centre edge lengths should be about 157.5 mm. Check alignment and height on the real board.
5. Inspect the path, then select **Move to next square** once per move. The order snakes from A1 across each row through row 8. The next square is offered only after feedback is within 12 units of the target. Stop, or an unconfirmed move, does not advance the count.

**Save corners in this browser** keeps all four corners across reloads and firmware uploads. Apply manual edits with each row's Save button first. **Load saved corners** checks the four stored targets, restores the fields, and does not move. It clears the 64-square check and the step count. Invalid stored data leaves the current corners alone. Storage is this browser profile and this controller address. Another browser, another address, or cleared site data will not have it. **Delete saved corners** removes only the stored copy. **Clear calibration** clears the page. Nothing loads or moves on startup.

**Export corners file** downloads a JSON backup. **Import corners file** uses the same checks as Load, never moves the arm, and leaves the current corners unchanged if the file is rejected. Save again in that browser if you want the imported set kept there. The import file must be under 4096 bytes.

Unsaved calibration and movement progress are lost on reload. Recalibrate if the board, arm, or tool moves. The model ignores tool-tip offset and does not prove the tip stays above the board. Joint-space moves can dip or collide between targets. Supervise every move and keep the power switch within reach.

### Optional board path tests

With all four corners defined, choose a path and select **Start selected test**. The 64-square check is not required. Edges and diagonals each have eight targets, which are preflighted and then visited once, including the start:

- Near edge A1 to H1, far edge A8 to H8, A edge A1 to A8, H edge H1 to H8
- Diagonal A1 to H8, and diagonal H1 to A8

Three longer paths are also available:

- **Outside square** walks the perimeter from A1 and returns to A1 (29 targets, counting the repeated start).
- **Closed square rings: outside to exact centre** closes the outer loop, steps in to B2, then C3, then D4. After the central 2 by 2 loop it moves to the exact centre, between D4, E4, D5 and E5. That is 69 targets, and every square centre is visited.
- **Closed square rings: exact centre to outside** is that route in reverse, from the centre back to A1.

Every target, including the exact centre, must pass preflight or the run does not start. Each path runs once. It does not change the manual square count. Motion is short simultaneous joint-space segments of at most 40 command units, at 50 position units per second. The tool path is not straight and is not collision-free. Inspect the move to the first point as well.

**Stop board test**, the main Stop button, loss of Wi-Fi, invalid feedback, an unconfirmed arrival, or a 1.5 second heartbeat timeout stops the test. Hiding or leaving the page cancels an automatic test. These are not emergency stops. Arrival uses the same 800 ms settle window as other XYZ moves. A persistent error reports the servo, target, and feedback, and does not skip the point.

**Board test diagnostics** shows the run and point, the square name when this page started the run, target XYZ, point targets, the short-segment targets, feedback, and signed segment error. It shows Moving, Settling, Stopped, or Completed, plus segment timing, heartbeat age, and feedback age. The controller keeps the last stop snapshot until the next board test or a reset, including after some other move clears the general error. After a communications loss the snapshot is the latest reading, which may be earlier than the moment of the stop. The latest 100 transitions can be copied from the page. Serial logs every issued and confirmed segment; the browser poll can miss a short one. Reloading the page keeps the controller snapshot and drops square names and the browser log. Diagnostics do not widen the movement limits.

## Automatic patterns

Select **Small joint sweep** or **Extreme joint grid** and start the pattern. The small sweep moves each bus servo 20 units either side of its initial position, clipped to the limits, then returns it. The extreme grid visits 27 reachable combinations of base and shoulder, with coupled forearm ranges so the parallel linkage stays in the kinematic model and above z = 10 mm:

| Servo 2 | Servo 3 positions |
| --- | --- |
| 200 | 490, 610, 730 |
| 450 | 490, 655, 820 |
| 700 | 490, 530, 570 |

Base positions are 0, 500 and 1000. The page lists the 27 points and shows the current target. After the last point the pattern reverses and repeats until stopped. Transitions move one joint at a time, lowering servo 3 before lowering servo 2. Feedback within 12 units counts as reached. Neither pattern moves the PWM servo or the suction cup.

Automatic patterns and Home command at most 50 position units per second: a 40-unit segment takes 800 ms, and a segment is at least 100 ms. Manual jogging stays at about 200 units per second. Pattern feedback may sit up to 12 units outside a software boundary. Commands stay inside the ranges. Invalid readings and larger boundary errors stop the pattern. A segment may settle for 800 ms after its commanded duration. A persistent miss stops the pattern rather than forcing the joint.

The extreme sweep can collide with the arm or the surroundings. Supervise it, clear every path, and keep the power switch within reach. The controller stops the pattern if the page closes, becomes hidden, the heartbeat expires, Wi-Fi disconnects, or feedback is invalid. Those checks cannot guarantee a safe stop.

The servo debug panel shows live feedback, the pattern target, completed grid points, and confirmed segments. The latest pattern failure keeps the servo, target, progress, and feedback. A dash means the reading was missing. The snapshot is replaced by the next pattern failure and is lost on reset. It stays visible after a stop or another movement.

The 1–27 table reports each point's target, Moving / Reached / Failed / Stopped, attempts, confirmed visits, and last feedback. The same events go to serial. The table survives Home and other moves, and resets on a new extreme run or a controller reset. The distinct-points count is how many of the 27 positions have been confirmed, not how many samples arrived.

Estimated XYZ bounds come from sampled joint feedback during the pattern. Samples outside the model are counted separately. The grid is three positions per joint, not a map of the physical workspace.

The PWM port 1 tool servo has no position feedback. The first enable applies the selected pulse immediately and can jump. Later 50-microsecond steps take two seconds. The displayed pulse is the command, not a measurement.

**Start suction** runs the pump. **Release object** turns it off and opens the vent valve for 500 ms. The displayed state is the command, not a pressure reading. Keep objects low and away from people. Release, reset, or power loss can drop an object. Do not leave the pump running unattended.

The page can store a reach you measured by hand, with the three bus readings at that moment. The largest value stays in that browser only. The page does not calculate reach or search for mechanical limits.

## What changed since v1

v1 is [`../hiwonder/`](../hiwonder/README.md), source revision `4e0c228e9ff4d670ebbd66bb85b48e0dadd24413`. Its `src/main.cpp` and `src/control_page.h` match that revision byte for byte. This update is the next commit on folder 48, `1cbe15d933bb0c34ffb9febe1907b804eb3f4499`, message "Add board test functionality with state management and feedback".

These firmware files are unchanged from v1, and from that earlier source revision:

- `src/kinematics.h`
- `test/pattern_limits.cpp`
- `platformio.ini`
- `.vscode/extensions.json`

`src/main.cpp` and `src/control_page.h` are the files that moved.

- **Checkers calibration on the page.** Record or type the four corner centres, save them in the browser, export or import a JSON file, preview all 64 centres, and step through them in snake order. The commit adds this so a fixed 180 mm board can be checked and walked one square at a time without putting coordinates in the sketch.
- **Automatic path tests.** `POST /api/board-test` takes `start`, `renew`, and `stop`, with a per-run token. Edges, diagonals, the perimeter, and the two closed-ring routes run once after every target passes preview. The commit's reason is a supervised board exercise with start, stop, and renew, instead of clicking all 64 squares. The run does not alter the manual square index.
- **Diagnostics.** Status JSON now includes `boardTestDebug`: run, point, segment target, feedback, timing, heartbeat age, and the stop reason. The page keeps the latest 100 transitions. Serial logs each issued and confirmed segment. The commit adds this so a missed point can be reported after the arm has stopped.
- **Bus reads retry.** A position read used to wait up to 100 ms once. It now tries up to three times, 40 ms each, with 3 ms between failed attempts. One dropped reply no longer fails the sample. A dead servo still returns in about 126 ms instead of 100 ms. Every feature that reads position uses this, including the status poll.
- **XYZ moves share one planner.** Manual XYZ and board tests both use `startXyzMotion`. Starting feedback may be up to 12 units outside a software limit, which is the tolerance patterns already used; v1 rejected an XYZ move unless the reading was strictly inside the command range. The outgoing command is still clamped inside the range. Confirmation starts checking 300 ms after the commanded duration. A valid reading that is still more than 12 units off may settle until 800 ms after the commanded duration, the same allowance as a pattern segment (`kPatternSettleMs`). The error names the servo, target, and feedback. v1 failed at 300 ms and did not name the servo. Manual XYZ timing is unchanged: 5 ms per position unit, at least 1 second. Board-test segments stay at most 40 units, at 20 ms per unit, at least 100 ms.
- **Corner estimate.** `GET /api/xyz-current` reads the three servos, clamps a tolerance-band reading to the nearest legal command, and returns the forward-kinematics point. **Record A1** and the other corner buttons call it. It does not move the arm. v1 had no corner API.
- **Stop reason.** `stopMovement` stores why a board test ended. Wi-Fi loss is recorded as "Wi-Fi disconnected". Hiding the page or pressing Stop cancels an automatic test in the browser and stops motion on the controller.
- **Rejected tests.** A bad token, action, point count (must be 1 to 69), non-finite coordinate, or unreachable point returns HTTP 400. Starting a test while something else is moving returns HTTP 409.

Pins, suction timing, Home midpoints, the 27-point grid, the PWM tool servo, and the software command ranges are the same as v1.

## What this publication changes

The firmware matches source revision `1cbe15d933bb0c34ffb9febe1907b804eb3f4499` except for the local-settings files:

- Wi-Fi credentials in the source were already the placeholders in `include/wifi_secrets_example.h` (`YOUR_2_4_GHZ_WIFI_NAME` and `YOUR_WIFI_PASSWORD`). No network name or password was in the firmware. This copy adds the same short comment used in v1. `src/main.cpp` still includes `wifi_secrets.h`.
- `.gitignore` lists `include/wifi_secrets.h`, plus the PlatformIO build tree and editor caches. The source folder's ignore file does not name that header. Do not commit the filled-in file.
- Build commands here use a shell `cp`. The source README shows a PowerShell prompt for the same three `pio` commands.
