# Hiwonder MaxArm (v3)

PlatformIO firmware for the Hiwonder (LewanSoul) MaxArm. An ESP32 on the controller board serves two browser pages: a manual control page for the three bus servos, the PWM tool servo on port 1, and the suction cup, and a checkers page that asks Gemini for the arm's move and then picks and places that piece. The arm does not move on startup.

This directory is the later export of project 48 from `directorcia/iot-projects` `main`, source revision `1520016f7c07edb5f95e1da38965d327fd2d9f4e` (10 December 2026). That commit's parent is the v2 revision. Earlier publications stay in [`../hiwonder/`](../hiwonder/README.md) (v1) and [`../hiwonder-v2/`](../hiwonder-v2/README.md) (v2). Firmware behaviour below is this v3 tree. Open this folder in PlatformIO. It is a separate project from v1 and v2.

## Hardware

- Hiwonder MaxArm controller: ESP32 (`espressif32` / `esp32dev`, Arduino core 2.x)
- Three bus servos. Serial is GPIO 35 (RX) and GPIO 12 (TX), with direction pins GPIO 13 and GPIO 14
- PWM tool servo on port 1, GPIO 15
- Suction pump on GPIO 21 and GPIO 19, vent valve on GPIO 18 and GPIO 5
- The MaxArm actuator supply for the servos and pump. USB is for programming and the serial log
- For the checkers page, the controller's Wi-Fi network must also reach the public Gemini HTTPS endpoint. The browser only talks to the controller

Pin assignments, PWM port, and the manufacturer's servo notes follow the [Hiwonder MaxArm hardware guide](https://wiki.hiwonder.com/projects/MaxArm/en/latest/docs/5.Hardware_Basic_Learnig_formatted.html). Pump, valve, and release timing follow Hiwonder's [suction example](https://github.com/Hiwonder/MaxArm/tree/main/Arduino/hardware_basics/%E6%8E%A7%E5%88%B6%E6%B0%94%E6%B3%B5/Nozzle_Control).

Disconnect the actuator power adapter and secure the arm before uploading or changing wiring. ESP32 reset and boot can affect GPIO pins. Uploading replaces the board's existing firmware. This sketch does not restore the original MaxArm software.

## How it works

`src/main.cpp` joins Wi-Fi, then serves two pages. `/` is the manual page embedded in `src/control_page.h`. `/checkers` is the checkers page embedded in `src/checkers_page.h`. The browser calls a small JSON API on the controller. There is no login.

Bus servos sit on a half-duplex serial link. Before a move, the firmware reads the three positions, checks them in `src/kinematics.h`, and sends a timed position packet. Manual steps, jogging, Home, automatic patterns, XYZ moves, the checkers board tests, and pick-and-place all go through that path. Patterns, board tests, and pick-and-place keep moving only while the open page renews a 1.5 second lease. If the lease expires, the page is hidden, Wi-Fi drops, or a reading fails its check, the firmware sends a stop and records why. That stop is not an emergency stop and does not prove a servo received it. Switch off actuator power if the arm behaves unexpectedly.

The suction pump is separate from movement. Stop does not release it. From v3, a hold still ends by itself after 60 seconds: the pump switches off and the vent valve opens for 500 ms, including when Wi-Fi is down. Until that timer fires, a Wi-Fi drop leaves the pump running. See [Suction](#suction).

Software command ranges, from `kinematics::kServo*Min/Max/Mid`, are servo 1: 0–1000, servo 2: 200–700, and servo 3: 490–1000. Hiwonder's own notes use 0–1000, with an example limit of servo 2 ≤ 700 and servo 3 ≥ 470. Servo 2's minimum of 200 was selected for this arm. Servo 3's minimum was raised after it repeatedly failed to reach 470. Feedback may sit up to 12 units outside those command ranges (`kFeedbackTolerance`); a command is still clamped inside the range. The ranges do not prevent collisions.

The checkers page keeps the game in the browser. It posts a prompt to the controller, and the controller calls Gemini with the key from `include/gemini_config.h`. The key is not in the page. The controller does not check the TLS certificate on that call (`WiFiClientSecure::setInsecure()`). Treat the key, the controller, and the network accordingly.

## Setup

From this directory, create the two local headers. Both are listed in `.gitignore`. The committed files are the `*_example.h` templates only.

### Wi-Fi

```bash
cp include/wifi_secrets_example.h include/wifi_secrets.h
```

Edit `include/wifi_secrets.h`. It must define:

- `wifi_secrets::ssid` — the 2.4 GHz network name
- `wifi_secrets::password` — that network's password

`src/main.cpp` includes `wifi_secrets.h`, so the copy has to exist before the project will compile. The placeholders in the example (`YOUR_2_4_GHZ_WIFI_NAME` and `YOUR_WIFI_PASSWORD`) are not a real network. Do not commit the filled-in file. After you fill it in, the compiled binary contains those credentials, so keep firmware binaries private too.

### Gemini

The manual page builds and runs without a real Gemini key. The checkers page's arm turn does not. Create the header either way, because `src/main.cpp` includes it:

```bash
cp include/gemini_config_example.h include/gemini_config.h
```

Edit `include/gemini_config.h`:

- `GEMINI_URL` — full HTTPS `generateContent` URL, including the model. The example points at Google's public endpoint for `gemini-flash-latest`. Change the model path only when the key is allowed to call a different model.
- `GEMINI_API_KEY` — the key sent as the `x-goog-api-key` header.

Leave the key as `YOUR_GEMINI_API_KEY` and `/api/checkers-move` answers HTTP 500 with "Set the Gemini API key in include/gemini_config.h." A real key is compiled into the firmware. Do not commit `gemini_config.h`, and do not share the binary.

The ESP32 must be able to open an outbound HTTPS connection to the host in `GEMINI_URL`. The browser does not call Gemini itself.

## Build and flash

```bash
pio run -e maxarm
pio run -e maxarm -t upload
pio device monitor -b 115200
```

The serial monitor prints the controller's address after Wi-Fi connects. Open that address in a browser on the same network. The manual page is `/`. The checkers page is `/checkers`, also linked from the top of the manual page.

The site has no login, and HTTP commands are not encrypted. Anyone who can reach the controller can move the arm and, once a real key is compiled in, can spend that key through `/api/checkers-move`. Use only a trusted, isolated local network and do not expose the controller to the internet.

`test/pattern_limits.cpp` is a set of compile-time checks on the feedback tolerance and the extreme-grid limits. `pio run` builds `src/` only, so those checks are not part of the firmware image. They are unchanged from v1 and v2.

Every state-changing request must send the header `X-MaxArm-Request: 1`. The `Host` header must be the controller's own address, with or without `:80`. Anything else is HTTP 403. That blocks a bare cross-site form post. It is not authentication: any client that can set the header and reach the address can call the API.

## Control and reach

Secure the arm, clear its workspace, and keep hands and objects away. Reconnect the specified actuator power supply only when ready. Each bus-servo button reads the current position and requests a 20-unit step over two seconds. The **Hold -/+** buttons jog at approximately 200 bus-servo units per second, or 200 microseconds per second for the enabled PWM tool servo. Release the button to stop. If hold messages stop arriving, the controller stops the jog. Bus-servo jog commands are limited to short segments.

**Read stored servo limits** queries the three servos without commanding movement. An unavailable reading means the response failed validation or timed out. Stored electronic limits are separate from the software ranges and do not establish safe mechanical travel.

**Home** moves the three bus servos in order to the software-range midpoints 500, 450 and 745, using short segments and position feedback. It also permits recovery from a readable position outside the software range: intermediate recovery commands can be outside that range but always move towards the midpoint. Check the entire path before starting. The movement stops on invalid feedback, loss of Wi-Fi or the page heartbeat, or the stop button. The PWM tool servo and suction are unchanged. Home does not move on startup.

The XYZ form accepts millimetres in the Hiwonder coordinate system and checks the inverse-kinematics solution against the joint limits. Use **Preview servo targets** to inspect the calculated positions without moving. The theoretical maximum radial reach is 291.34 mm and Z is limited to 255 mm; joint limits, pose and obstacles reduce the usable range. The commanded motion is a joint-space move, not a straight Cartesian path. Check the entire path and clearance before moving.

XYZ moves, including board corner and square visits, accept starting feedback up to 12 units outside a software limit. Commanded targets stay inside the strict software ranges. Unavailable feedback, or a reading more than 12 units outside a limit, prevents movement. After the commanded duration, a valid reading that is not yet within 12 units of the target may settle for up to 800 ms. No further move is sent during that wait. A persistent miss names the servo, the target, and the feedback, then stops.

## Checkers board calibration

The control page can step an 8 by 8 board, 180 by 180 mm, one square at a time. That is the same nominal board size as the tic-tac-toe board in [`../Tic-tac-toe/`](../Tic-tac-toe/README.md). Fix the board and arm in place and keep the tool unchanged. Label columns A to H the same way on every row. Row 1 is nearest the arm. Each square is 22.5 mm wide. The checkers page uses these same four corners. Calibrate on the manual page, or import a corners file on `/checkers`.

Record corners from the arm, or type them. **Save A1**, **Save H1**, **Save A8** and **Save H8** take X, Y and Z in millimetres in the same frame as the displayed estimates. Saving previews reachability and does not move the arm. An invalid or unreachable entry leaves the saved corner unchanged. Editing a field does nothing until that row's Save button is used. A live recording fills the matching fields.

1. With the servos, put the tool above the centre of A1 at a safe hover height. Wait until motion stops, then select **Record A1**. Recording accepts feedback up to 12 units outside a software limit and estimates that reading at the nearest permitted position (S2 = 199 is estimated at 200). Command limits are unchanged. A missing reading, or a larger boundary error, is rejected.
2. Repeat at H1, A8 and H8, at the same hover height. Each recording uses live feedback and the forward model, not a measured tool tip. **Move to A1**, **Move to H1**, **Move to A8** or **Move to H8** repeats that recorded hover so you can check it, including before all four corners exist and before the 64-square check. Inspect the whole path first. A corner visit does not advance the square count.
3. **Hover Z offset (mm)** adds 0 to 80 mm to Z for the square check, the square steps, and the path tests. Saved corner coordinates stay as recorded. Raising Z by 25 to 30 mm keeps near-row squares clear of servo 3's physical folding region near 925, and gives far-row squares more margin above servo 2's lower limit of 200. Pick-and-place and the checkers page use their own Pick/place and Travel offsets, not this hover offset.
4. **Check all 64 square centres** interpolates the corners, plus any hover offset, and previews each target without moving. It lists rejected squares and notes any square that needs S3 > 920. The four corner-centre edge lengths should be about 157.5 mm. Check alignment and height on the real board.
5. Inspect the path, then select **Move to next square** once per move. The order snakes from A1 across each row through row 8. The next square is offered only after feedback is within 12 units of the target. Stop, or an unconfirmed move, does not advance the count.

**Save corners in this browser** keeps all four corners across reloads and firmware uploads, under the key `maxarm-board-corners-v1`. Apply manual edits with each row's Save button first. **Load saved corners** checks the four stored targets, restores the fields, and does not move. It clears the 64-square check and the step count. Invalid stored data leaves the current corners alone. Storage is this browser profile and this controller address. Another browser, another address, or cleared site data will not have it. The checkers page reads the same key. **Delete saved corners** removes only the stored copy. **Clear calibration** clears the manual page. Nothing loads or moves on startup.

**Export corners file** downloads a JSON backup. **Import corners file** uses the same checks as Load, never moves the arm, and leaves the current corners unchanged if the file is rejected. Save again in that browser if you want the imported set kept there. The import file must be under 4096 bytes. On `/checkers`, a successful import also writes `maxarm-board-corners-v1`.

Unsaved calibration and movement progress are lost on reload. Recalibrate if the board, arm, or tool moves. The model ignores tool-tip offset and does not prove the tip stays above the board. Joint-space moves can dip or collide between targets. Supervise every move and keep the power switch within reach.

## Pick and place

On the manual page, once all four corners are defined, choose a **From square** and a different **To square**. Defaults are C3 and D4. Set **Pick/place Z offset (mm)** from -30 to 60 (default 0) and **Travel Z offset (mm)** from 0 to 80 (default 30). Travel Z must be greater than Pick/place Z. **Use suction cup** is checked by default. Uncheck it for a dry run.

**Pick and place** previews four waypoints with `/api/xyz-preview` and does not move until all four pass: above the source at Travel Z, down at the source at Pick/place Z, above the destination at Travel Z, and down at the destination at Pick/place Z. It then runs three short board-test sequences, the same segmented motion and 1.5 second heartbeat as the path tests:

1. Move above the source, then lower to Pick/place Z.
2. If suction is checked, `hold` and wait 600 ms.
3. Lift to Travel Z above the source, move across at Travel Z, and lower to Pick/place Z on the destination.
4. If suction is checked, `release` and wait 700 ms so the valve finishes venting before the lift.
5. Lift back to Travel Z above the destination.

Each sequence is its own `/api/board-test` run with its own token. The tool path is joint space, not a straight line, and it is not collision-free. Inspect the move to the first point as well.

**Stop pick and place**, the main Stop button, hiding the page, loss of Wi-Fi, invalid feedback, an unconfirmed arrival, or a missed heartbeat stops the motion. These are not emergency stops. If suction was already holding when the run stops or is cancelled, the pump is left on so the piece is not dropped by the stop itself. Use **Release object** when it is safe to let go. The 60 second hold limit still applies. See [Suction](#suction).

## Playing checkers with Gemini

Open **Play Checkers (Gemini)** on the manual page, or go to `/checkers`.

The on-screen board is 8 by 8. Row 1 is the arm side (drawn at the top) and row 8 is the human side (drawn at the bottom). Columns are drawn H through A from left to right, so match the square name, not the left-to-right screen position, to the physical board. Dark squares are those where the zero-based row and column sum is even, which includes A1. Pieces start on dark squares only.

- The arm plays red pieces, `a`, on rows 1–3, moving towards row 8. A red king is `A` and may move one square on any diagonal.
- The human plays dark pieces, `h`, on rows 6–8, moving towards row 1. A dark king is `H`.
- A man moves one square diagonally forwards. A capture jumps an adjacent opposing piece onto the empty square beyond it.
- A jump is mandatory. If any jump exists, a non-capture is illegal. Further jumps in the same turn are taken while they exist.
- Landing on the far row kings the piece, and that promotion ends the turn even if another jump would be possible as a king.
- A side with no legal move loses. The page does not track a draw.

**First turn** chooses Human (the default) or Arm (Gemini). **New game** resets the on-screen board. The game, the move history, and a half-finished arm turn live only in this page. A reload starts a new game. Corners in `maxarm-board-corners-v1` remain.

The human moves their own piece on the physical board. The arm does not pick up the human's piece. Click the piece and a highlighted destination, or choose the move in **Your legal move**, then **Submit my move**. The page updates its board and, if the game is not over, starts the arm's turn.

The arm's turn builds a prompt from the board, the last ten moves, and the exact list of legal move keys, and posts it to `/api/checkers-move`. Gemini is asked for JSON only: `{"move":"<one key from the list>","reason":"<one sentence>"}`. The page ignores thought parts, accepts a move only when it matches a legal key, and shows the reason. An illegal or unreadable reply does not move the arm. **Consult Gemini & move arm** retries the request.

When **Move arm physically** is checked (the default), a legal choice is then the same four-waypoint pick and place as the manual page, from the move's start square to its final square, using this page's Pick/place Z, Travel Z, and suction checkbox. A multi-jump is still one pick and one place between the first square and the last square. The arm does not visit the jumped squares and does not lift captured pieces. After the move, the page tells you which captured pieces to take off the board and, if the arm piece kinged, which square to crown. Those are manual steps.

Uncheck **Move arm physically** to update the on-screen game without moving. Uncheck **Use suction cup** for a dry path.

If the physical move fails after Gemini has chosen, the choice is kept. **Retry arm move** runs that same choice again without a new Gemini call. **Mark move done on board** applies it to the on-screen board when you have finished the move yourself. **STOP ARM** cancels the page task and posts `/api/stop`. It does not release suction. **Release suction** posts `release`. Hiding the tab cancels a move that is already in progress. It does not cancel the Gemini request while the page is still waiting for the reply.

**Arm & Gemini diagnostics** keeps the latest 80 lines in the page: waypoint checks, Gemini model, finish reason, token counts, the first part of the reply text, and errors. Nothing there is stored on the controller. The serial log prints the Gemini HTTP status, the elapsed time, and the body length. It does not print the key or the body.

The controller will forward any prompt of 1 to 6000 characters that passes the host and header checks. The checkers page is not the only client that can call `/api/checkers-move`. While a move, jog, pattern, or board test is running, the call returns HTTP 409.

## Optional board path tests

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

The PWM port 1 tool servo has no position feedback. The first enable applies the selected pulse immediately and can jump. Later 50-microsecond steps take two seconds. The displayed pulse is the command, not a measurement. The accepted pulse range is 500 to 2500 microseconds.

## Suction

**Start suction** runs the pump (`action=hold`). **Release object** turns it off and opens the vent valve for 500 ms (`action=release`). The displayed state is the command (`holding`, `releasing`, or `off`), not a pressure reading. Keep objects low and away from people. Release, reset, or power loss can drop an object.

v3 adds a hold limit of 60 seconds (`kPumpMaxHoldMs`). `updateSuction()` runs from `loop()` whether or not Wi-Fi is up. When a hold reaches 60 seconds the firmware switches the pump off, opens the valve, and prints `Suction auto-released after 60s safety timeout.` A later `hold` starts the 60 seconds again. A `release` while a release is already in progress starts the 500 ms vent again. v2 ignored that second release until the valve had closed. A `hold` during the vent still returns HTTP 409 until the valve closes.

A pick-and-place or checkers carry that is still holding at 60 seconds will drop the piece even though the page still expects to be holding. The page's own 600 ms pick dwell and 700 ms place dwell are much shorter than that. A long, blocked, or retried carry can reach the limit. Do not leave the pump running unattended. Stop still does not release suction. The 60 second timer is the only automatic release.

## API

All routes are on port 80. GET pages and GET JSON require a `Host` of the controller address. POST routes also require `X-MaxArm-Request: 1`. Error bodies are JSON `{"error":"..."}` unless noted. There is no authentication.

| Method and path | Role |
| --- | --- |
| `GET /` | Manual control page |
| `GET /checkers` | Checkers page |
| `GET /api/status` | Positions, busy flag, PWM, pattern progress, grid reports, suction state, `boardTestDebug`, and the last error |
| `GET /api/extreme-points` | The 27 extreme-grid targets, no movement |
| `GET /api/limits` | Stored electronic limits for servos 1–3. HTTP 409 if something is moving. A failed read is `null` |
| `GET /api/xyz-current` | Read the three servos, clamp a tolerance-band reading to the nearest legal command, and return the forward-kinematics point. Does not move |
| `POST /api/move` | `id` 1–3 and `step` of -20 or 20. Two-second move. HTTP 409 if busy, HTTP 503 if the servo does not answer |
| `POST /api/jog` | `action` `start`, `renew`, or `stop`, plus `token` (8–40 characters). Start also takes `id` 1–4 and `direction` -1 or 1. Servo 4 is the PWM tool and must already be enabled |
| `POST /api/pattern` | `action` and `token`. Start also takes `kind`: `small`, `extremes`, or `home` |
| `POST /api/xyz-preview` | `x`, `y`, `z` in millimetres. Checks inverse kinematics and does not move |
| `POST /api/xyz` | `x`, `y`, `z`. Joint-space move, 5 ms per position unit, at least 1 second |
| `POST /api/board-test` | `action` `start`, `renew`, or `stop`, plus `token`. Start also takes `count` (1–69) and `x0`,`y0`,`z0` … for each point. Renew returns `running`, `completed`, `debug`, and `error` |
| `POST /api/pwm-enable` | `pulse` from 500 to 2500. Applied immediately. HTTP 409 if PWM is already on or a move is in progress |
| `POST /api/pwm-step` | `step` of -50 or 50 microseconds, over two seconds |
| `POST /api/suction` | `action` `hold` or `release` |
| `POST /api/stop` | Stop the current bus or PWM motion. Does not change suction. Clears the last error |
| `POST /api/checkers-move` | `prompt`, length 1–6000. Forwards one Gemini `generateContent` request and returns the raw JSON body on HTTP 200 |

`/api/checkers-move` details:

- HTTP 409 when any motion is in progress, including a board test used by pick-and-place.
- HTTP 500 when the key is missing or still `YOUR_GEMINI_API_KEY`.
- HTTP 400 when the prompt is empty or longer than 6000 characters.
- HTTP 502 when the HTTPS client cannot start, or Gemini answers with anything other than HTTP 200. The error names the HTTP status and does not include Gemini's body.
- The outbound JSON sets `maxOutputTokens` to 1536, `thinkingBudget` to 256, and `responseMimeType` to `application/json`. `jsonEscape` escapes quotes, backslashes, and the usual whitespace, and drops other characters below 0x20.
- The client timeout is 25 seconds. Certificate verification is off.
- Serial records the status code, duration, and body length only.

Unknown paths return text `Not found` with HTTP 404.

## What changed since v2

v2 is [`../hiwonder-v2/`](../hiwonder-v2/README.md), source revision `1cbe15d933bb0c34ffb9febe1907b804eb3f4499` (8 December 2026). v1 is [`../hiwonder/`](../hiwonder/README.md), source revision `4e0c228e9ff4d670ebbd66bb85b48e0dadd24413`. v2's own README records what that revision added on top of v1: checkers calibration, automatic path tests, diagnostics, bus-read retries, and the shared XYZ planner.

v3 is the next commit on folder 48, and the current `main` of that repo. There is no later commit. The message is "Add Gemini integration for checkers game and implement suction control timeout". The commit touches five paths. Compared with the files in `../hiwonder-v2`, the firmware differences are these.

These files are unchanged from v2, byte for byte:

- `src/kinematics.h`
- `test/pattern_limits.cpp`
- `platformio.ini`
- `.vscode/extensions.json`

`include/wifi_secrets_example.h` matches the v2 publication copy, including the comment block. The placeholders are the same strings the source already used.

### `src/main.cpp`

- Includes `HTTPClient.h`, `WiFiClientSecure.h`, `checkers_page.h`, and `gemini_config.h`.
- `kPumpMaxHoldMs` is 60000 and `holdStarted` records when `hold` was accepted. `updateSuction()` starts a release when that age is reached, and logs the 60 second timeout. v2 left a hold on until something posted `release`, including across a Wi-Fi drop.
- `hold` now stores `holdStarted`. `release` always turns the pump off, opens the valve, and restarts the 500 ms vent. v2 did that only when the state was not already `Releasing`.
- `jsonEscape` builds the Gemini request body.
- `checkersMove()` is the new `/api/checkers-move` handler described above.
- `setup()` registers `GET /checkers` and `POST /api/checkers-move`.

Pins, servo ranges, Home midpoints, the 27-point grid, the PWM tool, board-test limits, pattern timing, and the XYZ planner are the same calls as v2. The diff does not change those functions.

### `src/control_page.h`

- A **Play Checkers (Gemini)** link to `/checkers` sits beside **Stop current movement**.
- **Pick and place piece** adds the from/to selectors (default C3 to D4), the two Z offsets (defaults 0 and 30), the suction checkbox, and start/stop buttons.
- `squarePointAt` takes an explicit Z offset. `squarePoint` still uses the hover offset, so the 64-square check and the path tests are unchanged. `parseSquare` maps a name such as `C3` back to row and column.
- The board-test start handler's polling loop is now `runBoardSequence`. The preflight, the token, the renew loop, and the completion text are the same. Pick-and-place calls that helper three times, with suction and the 600 ms / 700 ms dwells between the calls. A stop while holding tells you to use **Release object**.

### `src/checkers_page.h`

New file. It is the whole `/checkers` document: rules, calibration import, Gemini turn, and the physical pick-and-place. Nothing in v2 served this page. The behaviour is the [Playing checkers with Gemini](#playing-checkers-with-gemini) section.

### `include/gemini_config_example.h`

New file. v2 had no Gemini header. The example defines `GEMINI_URL` and `GEMINI_API_KEY`. The key placeholder is the text `checkersMove()` rejects.

### What did not change

The manual calibration flow, the 64-square snake, the edge, diagonal, perimeter, and ring tests, Home, the two automatic patterns, jogging, the PWM tool, and the software command ranges behave as they do in v2. The new pick-and-place and the checkers page reuse `/api/board-test`, `/api/xyz-preview`, `/api/suction`, and `/api/stop` rather than a new motion planner.

## What this publication changes

The firmware matches source revision `1520016f7c07edb5f95e1da38965d327fd2d9f4e` except for comments in the two example headers:

- `include/wifi_secrets_example.h` is the v2 publication copy. The source file had the same placeholders and no comment block. `src/main.cpp` still includes `wifi_secrets.h`.
- `include/gemini_config_example.h` keeps the source URL and the `YOUR_GEMINI_API_KEY` placeholder, and adds the copy instructions above them. `src/main.cpp` still includes `gemini_config.h`.

No network name, password, API key, private address, email address, or local path was in folder 48 at that revision. The committed examples are placeholders. This README is written for this repository. It is not a verbatim copy of the source README. It adds the API reference, the 60 second suction limit, the certificate note, and this comparison. The source README's pick-and-place and checkers sections describe the same page behaviour.

`.gitignore` in this folder names `include/wifi_secrets.h`, `include/gemini_config.h`, and the PlatformIO build tree. Folder 48's own ignore file does not name those headers. The private repo ignores them from its root ignore file (`wifi_secrets.h`, `gemini_config.h`, and `*_secrets.h`). This repository's root ignore file does not cover this directory, so the names have to be here. Do not commit the filled-in copies.

Build commands here use a shell `cp`. The source README shows a PowerShell prompt for the `pio` commands.
