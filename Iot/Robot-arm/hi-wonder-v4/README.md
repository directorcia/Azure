# Hiwonder MaxArm Connect Four (v4)

PlatformIO firmware for the Hiwonder (LewanSoul) MaxArm. An ESP32 on the controller board serves a manual control page, a Connect Four game page, a calibration page, and a read-only live display. The arm plays a horizontal 7×6 Connect Four game with suction-picked Ø26 mm × 1.5 mm discs. Yellow and Red can each be a human, the built-in AI, or an LLM. The arm does not move on startup.

This directory is a separate PlatformIO project from [`../hiwonder/`](../hiwonder/README.md) (v1), [`../hiwonder-v2/`](../hiwonder-v2/README.md) (v2), and [`../hiwonder-v3/`](../hiwonder-v3/README.md) (v3). Open this folder in PlatformIO. Earlier checkers firmware stays in those folders.

Demo video: [https://www.youtube.com/watch?v=UsePCDKxQbo](https://www.youtube.com/watch?v=UsePCDKxQbo)

## Features

- Horizontal Connect Four on a 215 × 190 mm board: columns 1–7 left to right, rows a–f from the arm outward. Software gravity still applies: every disc goes in the lowest empty cell of its column.
- Human, built-in AI, firmware Gemini, and browser-side LLM players. Human vs human, human vs computer, and computer vs computer are supported.
- The arm places every computer-controlled disc, including both colours in computer vs computer. Human players place their own discs and record the cell or column.
- Manual servo, jog, Home, XYZ, PWM tool, suction, and automatic pattern controls on `/`.
- Board and pickup calibration on `/calibrate` and on the game page, with JSON export/import.
- Read-only mobile display on `/display`.
- 3D-printed board v2 and piece holder v2 in [`3d-prints/`](3d-prints/README.md).

## Hardware and bill of materials

- Hiwonder MaxArm controller: ESP32 (`espressif32` / `esp32dev`, Arduino core 2.x), with the suction nozzle fitted
- Three bus servos. Serial is GPIO 35 (RX) and GPIO 12 (TX), with direction pins GPIO 13 and GPIO 14
- PWM tool servo on port 1, GPIO 15
- Suction pump on GPIO 21 and GPIO 19, vent valve on GPIO 18 and GPIO 5
- The MaxArm actuator supply for the servos and pump. USB is for programming and the serial log
- USB cable from the controller to the computer used for flashing
- 2.4 GHz Wi-Fi network that the ESP32 can join. The browser talks to the controller on that network
- 3D-printed Connect Four board v2 and one or two piece holders v2 (see [3D printed parts](#3d-printed-parts))
- Flat discs, Ø26 mm × 1.5 mm, typically yellow and red. A full Connect Four set is 21 discs per colour
- For firmware Gemini, the controller's Wi-Fi network must also reach the public Gemini HTTPS endpoint

Pin assignments, PWM port, and the manufacturer's servo notes follow the [Hiwonder MaxArm hardware guide](https://wiki.hiwonder.com/projects/MaxArm/en/latest/docs/5.Hardware_Basic_Learnig_formatted.html). Pump, valve, and release timing follow Hiwonder's [suction example](https://github.com/Hiwonder/MaxArm/tree/main/Arduino/hardware_basics/%E6%8E%A7%E5%88%B6%E6%B0%94%E6%B3%B5/Nozzle_Control).

Disconnect the actuator power adapter and secure the arm before uploading or changing wiring. ESP32 reset and boot can affect GPIO pins. Uploading replaces the board's existing firmware. This sketch does not restore the original MaxArm software.

## 3D printed parts

Print files, previews, cell coordinates, and mesh checks are in [`3d-prints/`](3d-prints/README.md).

![Board v2 with sample discs](3d-prints/board/previews/board_iso.png)

![Piece holder v2](3d-prints/piece-holder/previews/holder_v2_iso.png)

- **Board v2:** 215 × 190 × 7 mm, 7 × 6 cells of 28 mm, flush two-colour grid, numbered near edge. Print [`3d-prints/board/board.3mf`](3d-prints/board/board.3mf) in light and dark PLA. Cell centres are in [`3d-prints/board/cell_coordinates.csv`](3d-prints/board/cell_coordinates.csv).
- **Piece holder v2:** 64 × 64 mm base, 27.5 mm tall, holds 12 discs of 1.5 mm. Print [`3d-prints/piece-holder/connect4_piece_holder_v2.stl`](3d-prints/piece-holder/connect4_piece_holder_v2.stl) or the matching 3MF.

A full colour set of 21 discs does not fit in one holder. Top the stack up during a game, or use two holders. Details, tolerances, and slicer settings are in the 3D-print READMEs.

## How it works

`src/main.cpp` joins Wi-Fi, then serves the pages. `/` is the manual page in `src/control_page.h`. `/connect4` is the game page in `src/connect4_page.h`. `/calibrate` is `src/calibration_page.h`. `/display` is `src/display_page.h`. Shared browser helpers are `src/arm_sequence.h` and `src/connect4_players.h`. The browser calls a small JSON API on the controller. There is no login.

Bus servos sit on a half-duplex serial link. Before a move, the firmware reads the three positions, checks them in `src/kinematics.h`, and sends a timed position packet. Manual steps, jogging, Home, automatic patterns, XYZ moves, calibration tests, and Connect Four pick-and-place all go through that path. Patterns and board tests keep moving only while the open page renews a 3 second lease. If the lease expires, the page is hidden, Wi-Fi drops, or a reading fails its check, the firmware sends a stop and records why. That stop is not an emergency stop and does not prove a servo received it. Switch off actuator power if the arm behaves unexpectedly.

The suction pump is separate from movement. Stop does not release it. A hold still ends by itself after 60 seconds: the pump switches off and the vent valve opens for 500 ms, including when Wi-Fi is down. Until that timer fires, a Wi-Fi drop leaves the pump running. The game page stops starting further motion once a hold reaches 50 seconds.

Software command ranges, from `kinematics::kServo*Min/Max/Mid`, are servo 1: 0–1000, servo 2: 200–700, and servo 3: 490–1000. Feedback may sit up to 12 units outside those command ranges (`kFeedbackTolerance`); a command is still clamped inside the range. Inverse kinematics also rejects targets with servo 3 above 940 or linkage beta below 25°. The ranges do not prevent collisions.

The game lives in the browser. Built-in AI runs in the page. Browser LLM players call the chosen provider directly. **Gemini (firmware key)** posts a prompt to `/api/connect4-move`, and the controller calls Gemini with the key from `include/gemini_config.h`. That key is not in the page. The controller does not check the TLS certificate on that call (`WiFiClientSecure::setInsecure()`). Treat the key, the controller, and the network accordingly.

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

The manual page, built-in AI, and browser-side LLM players run without a real Gemini key. **Gemini (firmware key)** does not. Create the header either way, because `src/main.cpp` includes it:

```bash
cp include/gemini_config_example.h include/gemini_config.h
```

Edit `include/gemini_config.h`:

- `GEMINI_URL` — full HTTPS `generateContent` URL, including the model. The example points at Google's public endpoint for `gemini-flash-latest`. Change the model path only when the key is allowed to call a different model.
- `GEMINI_API_KEY` — the key sent as the `x-goog-api-key` header.

Leave the key as `YOUR_GEMINI_API_KEY` and `/api/connect4-move` answers HTTP 500 with "Set the Gemini API key in include/gemini_config.h." A real key is compiled into the firmware. Do not commit `gemini_config.h`, and do not share the binary.

The ESP32 must be able to open an outbound HTTPS connection to the host in `GEMINI_URL`. Browser LLM players do not use this firmware key.

## Build and flash

Install [Visual Studio Code](https://code.visualstudio.com/) and the PlatformIO IDE extension. Open this `hi-wonder-v4` folder. PlatformIO uses `platformio.ini` (`env:maxarm`, `esp32dev`, Arduino).

From this directory, with the two local headers in place:

```bash
pio run -e maxarm
pio run -e maxarm -t upload
pio device monitor -b 115200
```

In VS Code you can use PlatformIO: Build, Upload, and Serial Monitor at 115200 baud.

The serial monitor prints `Open http://` and the controller's address after Wi-Fi connects, then repeats that line every 15 seconds. Open that address in a browser on the same network. The manual page is `/`. The game is `/connect4`, also linked from the top of the manual page as **Play Connect Four (Human, AI or LLM)**.

The site has no login, and HTTP commands are not encrypted. Anyone who can reach the controller can move the arm and, once a real firmware Gemini key is compiled in, can spend that key through `/api/connect4-move`. Use only a trusted, isolated local network and do not expose the controller to the internet.

Every state-changing request must send the header `X-MaxArm-Request: 1`. The `Host` header must be the controller's own address, with or without `:80`. Anything else is HTTP 403. That blocks a bare cross-site form post. It is not authentication: any client that can set the header and reach the address can call the API.

## Configuring players

On `/connect4`, expand **Player settings and API keys**. Choose a player independently for Yellow and Red, then choose the first colour and select **New game**. Settings changes apply only to the next game. Importing a file never starts motion.

- **Human**: place the disc on the physical board, then select that cell or its column on the screen. A cell selection must be the lowest empty cell in that column.
- **Built-in AI**: local negamax search with alpha-beta pruning, iterative deepening, centre-first ordering, and a node budget. Beginner, Casual, Club, and Expert use depths 1, 3, 5, and 7 with node budgets 400, 8000, 28000, and 70000. No API key, network request, or LLM is involved.
- **Gemini (firmware key)**: the controller calls Gemini with the key in `include/gemini_config.h`. The browser never sees that key.
- **LLM (API key)**: OpenAI, Anthropic, Google Gemini, DeepSeek, Groq, Grok (xAI), OpenRouter, or a Custom OpenAI-compatible chat-completions URL (including a local Ollama server). Each colour has its own provider, editable model ID, and password-masked key. Default models in `src/connect4_players.h` are `gpt-4.1-mini`, `claude-sonnet-4-6`, `gemini-2.5-flash`, `deepseek-chat`, `llama-3.3-70b-versatile`, `grok-4.5`, `openai/gpt-4.1-mini`, and custom `llama3.2` at `http://127.0.0.1:11434/v1/chat/completions`. Use a model your account actually supports. Groq and Grok are different providers. Custom endpoints can omit the key; use the complete chat-completions URL.

**Export player JSON** downloads `maxarm-connect4-players.json`, separate from calibration. Check **Include API keys** to include plain-text keys; otherwise keys are omitted. **Import player JSON** validates both players before applying either, and accepts schema `maxarm-connect4-players-v1`. Files without keys clear the entered keys. Keys are not automatically stored in browser storage or on the ESP32. Keep exported keys private; do not commit them. Changing a provider clears its entered key.

Browser LLM requests go directly to the chosen provider over HTTPS (or the configured custom HTTP(S) endpoint), with only game rules, board state, history, and legal columns. They may incur charges. The provider must allow browser CORS requests; custom local servers may also require browser private-network permission. Requests time out after 60 seconds. STOP cancels pending browser LLM work and active arm moves; cancellation may still be billable. HTTP failures, truncation, invalid JSON, and illegal moves pause play. The page accepts a move only when the reply names a legal column.

Computer turns choose and execute automatically. If both colours are computers, play continues until a win, draw, stop, or error. Choosing a computer to go first also starts its turn automatically. Suction is unchecked by default for a dry run, which records a simulated arm move without placing a physical disc. Enable suction for real play.

## Calibration

Use a flat, horizontal board. Label columns 1–7 left to right and rows a–f from the arm outward, with row a nearest the arm and next to the printed numbers. `a1` is the near-left cell and `f7` the far-right cell. [`3d-prints/board/cell_coordinates.csv`](3d-prints/board/cell_coordinates.csv) lists each cell centre on the printed board: origin at the front-left outer corner, and also relative to the board centre. Firmware names map as column 1–7 and row a = printed row 1 through row f = printed row 6.

As a starting position only, place the board with its nearest edge about 80–120 mm in front of the arm's base rotation centre, and the board surface 20–40 mm below the arm base mounting level. Keep the entire 215 mm side approximately parallel to the arm base edge. These ranges are not guaranteed reach or clearance values: record and preview all four calibration corners and stop if any actual path is unsafe.

Open `/calibrate`, or use the calibration card on `/connect4`. Fix the board, holder, and arm in place. Use **Manual arm controls** on `/` to position the suction cup. Servos 1–3 offer 1-, 5-, and 20-unit steps. Those are servo position units, not millimetres.

1. Record or type XYZ at disc placement height for the centres of **a1**, **a7**, **f1**, and **f7**. Recording uses servo feedback and the arm model, not a measured tool tip. **Record current** fills the matching fields.
2. Optionally record **a4** at the near-row midpoint if row a bows toward row b. When `a4` is present, row a curves through a1 → a4 → a7. Rows b–f and pickup stay unchanged.
3. Record **Pickup** at the top of the full loaded stack, not at the table. For 1.5 mm discs, set **Drop per piece** to 1.5 and **Full pickup stack pieces** to the actual count (1–42). Starting pickup Z must leave `(stackCount - 1) × drop` of downward reach. Twelve 1.5 mm discs need 16.5 mm below the full-stack pickup height.
4. Set **Travel height above each point** (default 30 mm). Automatic clearance is at least 15 mm even if a smaller travel height was entered.
5. **Check all positions and save** (game page) or **Preview all positions and save** (calibration page) previews every pickup height and clearance, plus all 42 cells and their travel-height positions, without moving. Saving is rejected if any point is unreachable. Raise or reposition the physical pickup support and record it again; editing stored Z alone would miss the pieces.
6. **Load saved calibration** / **Load browser copy** restores the browser copy and does not move. Nothing loads or moves on startup. Recalibrate whenever the arm, board, holder, or tool changes.

**Apply measured row a correction** is optional and off by default. It shifts a1–a7 5 mm left, a1/a2/a6/a7 10 mm toward the arm, and a3/a4/a5 20 mm toward the arm along the calibrated board XY axes. Moving the physical board slightly further from the arm and recalibrating is safer than relying on that offset.

On `/calibrate`, **Test selected position** visits pickup or any selected cell. **Test pickup and place** moves from pickup to a selected empty cell. **Test multiple pieces** places 2–7 pieces in a row, column, or diagonal. Both tests preview waypoints and ask for confirmation. Use dry runs first; suction is off by default. These tests do not update the game state. Clear the board before starting a game.

Calibration is stored in this browser under `maxarm-connect4-calibration-v1`. **Export JSON file** downloads `maxarm-connect4-calibration.json`. Import uses the same checks and does not move the arm. Older files without `stackCount` default to 42; set the actual count and save.

Every automatic game or calibration-test movement starts with a 15 mm lift above the estimated current position, then travels at the higher of the two clearance heights before lowering. Manual servo, jog, XYZ, and pattern controls do not add this lift. Joint-space motion between points may dip. Inspect every path.

### Stacked pickup during a game

**Stacked pickup** is enabled by default. For computer vs computer, load alternating colours with the first computer's colour at the top. For human vs computer, load only the computer's colour. Every computer pickup lowers Z by the configured drop per piece. Dry runs also simulate consumption. An exhausted stack pauses without moving. Refill the full calibrated stack before **New game**. After a failed attempt, inspect the stack and correct **Pieces removed** before retrying. Uncheck **Stacked pickup** for single-disc, fixed-height pickup, replenished by hand before each computer turn. Continuous computer vs computer requires stacked pickup.

Before a new game with any computer player, the controller previews the entire stack range without moving. An unreachable last pickup blocks the game before any computer request or motion.

## Playing a game

Choose who goes first and start a new game with an empty physical board. Four in a horizontal, vertical, or diagonal line wins; a full board is a draw. The game state is lost on reload; reset the physical board before starting a new game.

Each arm attempt approaches pickup, optionally engages suction, waits 600 ms, lifts, travels to the selected cell, lowers, optionally releases suction, waits 700 ms, lifts, and returns to clearance height above the pickup point.

If a turn pauses, use **Resume computer turn** for a failed consultation or **Retry arm move** for a move that did not start. After an attempted movement, inspect the physical state before **Record manually placed disc** or **Prepare another arm attempt**, then **Retry arm move**. A retry starts again at the pickup point.

**STOP ARM** cancels the page task and posts `/api/stop`. It does not release suction. **Release suction** posts `release`. Switching tabs or dimming the screen does not abort an in-flight placement mid-air, so suction can still release normally. Closing the tab or losing Wi-Fi stops the arm via the 3 second controller heartbeat.

Open `/display` on a phone on the same Wi-Fi network for a read-only live view of the board, turn, status, arm movement, suction state, and move history. The game page publishes snapshots to `/api/game-state` without API keys.

## Manual controls

`/` keeps the inherited MaxArm controls: servo steps and jogs, stored limit reads, Home to 500, 450 and 745, the small joint sweep, the 27-point extreme grid, XYZ preview and move, PWM tool servo on port 1 (500–2500 µs), and suction hold/release.

Secure the arm, clear its workspace, and keep hands and objects away. Each bus-servo button reads the current position and requests a step over two seconds. Hold buttons jog at approximately 200 bus-servo units per second. Automatic patterns and Home command at most 50 position units per second. The extreme sweep can collide with the arm or the surroundings. Supervise it, clear every path, and keep the power switch within reach.

The XYZ form accepts millimetres in the Hiwonder coordinate system. The theoretical maximum radial reach is 291.34 mm and Z is limited to 255 mm. The commanded motion is a joint-space move, not a straight Cartesian path.

The PWM port 1 tool servo has no position feedback. The first enable applies the selected pulse immediately and can jump.

## Architecture

```
hi-wonder-v4/
  platformio.ini          PlatformIO env maxarm (esp32dev, Arduino)
  include/                example secret headers; local copies are gitignored
  src/main.cpp            Wi-Fi, HTTP API, servos, suction, Gemini proxy
  src/kinematics.h        joint limits, forward/inverse kinematics
  src/control_page.h      GET /
  src/connect4_page.h     GET /connect4
  src/calibration_page.h  GET /calibrate
  src/display_page.h      GET /display
  src/arm_sequence.h      GET /arm-sequence.js
  src/connect4_players.h  GET /connect4-players.js
  test/                   Node page tests and C++ limit checks
  3d-prints/              board v2 and piece holder v2
```

| Path | Role |
| --- | --- |
| `src/main.cpp` | Controller firmware: Wi-Fi, request checks, motion, suction, Gemini proxy, game-state cache |
| `src/kinematics.h` | Software servo ranges, feedback tolerance, kinematics |
| `src/control_page.h` | Manual arm page |
| `src/connect4_page.h` | Game UI, calibration card, stacked pickup, arm turns |
| `src/connect4_players.h` | Player settings, built-in AI, browser LLM clients |
| `src/calibration_page.h` | Dedicated calibration and movement tests |
| `src/display_page.h` | Read-only live display |
| `src/arm_sequence.h` | Shared cell interpolation, stack preview, board-test runner |
| `include/wifi_secrets_example.h` | Wi-Fi placeholder template |
| `include/gemini_config_example.h` | Gemini URL and key placeholder template |
| `test/connect4.test.js` | Game, players, suction timing, and display publication tests |
| `test/calibration.test.js` | Calibration save/load, a4, stack, and test-move checks |
| `test/pattern_limits.cpp` | Compile-time checks on limits, steps, and the extreme grid |
| `3d-prints/` | Printable board and holder, previews, CSV, verify JSON |

## API

All routes are on port 80. GET pages and GET JSON require a `Host` of the controller address. POST routes also require `X-MaxArm-Request: 1`. Error bodies are JSON `{"error":"..."}` unless noted. There is no authentication.

| Method and path | Role |
| --- | --- |
| `GET /` | Manual control page |
| `GET /connect4` | Connect Four page |
| `GET /calibrate` | Calibration page |
| `GET /display` | Read-only live display |
| `GET /arm-sequence.js` | Shared arm-sequence script |
| `GET /connect4-players.js` | Player and LLM script |
| `GET /api/status` | Positions, busy flag, PWM, pattern progress, grid reports, suction state, `boardTestDebug`, and the last error |
| `GET /api/extreme-points` | The 27 extreme-grid targets, no movement |
| `GET /api/limits` | Stored electronic limits for servos 1–3. HTTP 409 if something is moving. A failed read is `null` |
| `GET /api/xyz-current` | Read the three servos and return the forward-kinematics point. Does not move |
| `GET /api/game-state` | Latest published game snapshot plus arm moving/suction/board-test state |
| `POST /api/game-state` | `state` JSON object, 2–4096 characters. Caches the snapshot for `/display` |
| `POST /api/move` | `id` 1–3 and `step` from -20 to 20, excluding 0. Two-second move |
| `POST /api/jog` | `action` `start`, `renew`, or `stop`, plus `token` (8–40 characters). Start also takes `id` 1–4 and `direction` -1 or 1 |
| `POST /api/pattern` | `action` and `token`. Start also takes `kind`: `small`, `extremes`, or `home` |
| `POST /api/xyz-preview` | `x`, `y`, `z` in millimetres. Checks inverse kinematics and does not move |
| `POST /api/xyz` | `x`, `y`, `z`. Joint-space move |
| `POST /api/board-test` | `action` `start`, `renew`, or `stop`, plus `token`. Start also takes `count` (1–69) and `x0`,`y0`,`z0` … for each point |
| `POST /api/pwm-enable` | `pulse` from 500 to 2500 |
| `POST /api/pwm-step` | `step` of -50 or 50 microseconds, over two seconds |
| `POST /api/suction` | `action` `hold` or `release` |
| `POST /api/stop` | Stop the current bus or PWM motion. Does not change suction. Clears the last error |
| `POST /api/connect4-move` | `prompt`, length 1–6000. Forwards one Gemini `generateContent` request and returns the raw JSON body on HTTP 200 |

`/api/connect4-move` details:

- HTTP 409 when any motion is in progress.
- HTTP 500 when the key is missing or still `YOUR_GEMINI_API_KEY`.
- HTTP 400 when the prompt is empty or longer than 6000 characters.
- HTTP 502 when the HTTPS client cannot start, or Gemini answers with anything other than HTTP 200.
- The outbound JSON sets `maxOutputTokens` to 1536, `thinkingBudget` to 256, and `responseMimeType` to `application/json`.
- The client timeout is 25 seconds. Certificate verification is off.
- Serial records the status code, duration, and body length only.

Unknown paths return text `Not found` with HTTP 404.

## Running tests

The Node tests load the page scripts from `src/` and do not need the ESP32, Wi-Fi, or any paid LLM API.

```bash
cd Iot/Robot-arm/hi-wonder-v4
node --test test/calibration.test.js test/connect4.test.js
```

Compile-time checks on feedback tolerance, manual steps, board segments, and the extreme grid:

```bash
g++ -std=c++17 -Wall -Wextra -c test/pattern_limits.cpp -o /tmp/pattern_limits.o
```

`pio run` builds `src/` only, so `test/pattern_limits.cpp` is not part of the firmware image.

## Troubleshooting

- **Project will not compile.** Create `include/wifi_secrets.h` and `include/gemini_config.h` from the `_example.h` templates. Both headers are required even if you leave the Gemini key as the placeholder.
- **Serial monitor shows Wi-Fi status errors.** The ESP32 joins 2.4 GHz networks only. Check the SSID, password, and that the network is in range. The monitor prints `Wi-Fi not connected` every 15 seconds until the join succeeds.
- **Browser cannot open the page.** Use the numeric address printed on serial, on the same LAN. A hostname or a different port fails the `Host` check with HTTP 403.
- **Gemini firmware player returns HTTP 500.** Replace `YOUR_GEMINI_API_KEY` in `include/gemini_config.h` and flash again.
- **Browser LLM player fails immediately.** Enter a key, confirm the model ID, and check that the provider allows CORS from the controller's origin. For Ollama or another local server, use Custom and the full chat-completions URL, and allow private-network access if the browser asks.
- **Calibration save is rejected.** Preview names the first unreachable point. Move the board or holder, then record again. Do not only edit stored Z.
- **Arm misses the disc or the cell.** Recalibrate placement Z to the top of a disc on the board (printed board: disc top is 1.5 mm above the playing surface) and pickup Z to the top of the current stack. Confirm drop per piece matches the real disc thickness.
- **Holder runs out.** The v2 holder holds 12 discs at 1.5 mm. Pause, refill, reset **Pieces removed**, and resume.
- **Suction drops a disc mid-move.** A hold vents after 60 seconds. The game stops starting further motion at 50 seconds. Keep carries short and supervised.
- **Stop does not drop the disc.** Stop does not release suction. Use **Release suction** when it is safe.

## Safety

Secure the arm, clear its workspace, supervise every move, and keep the physical power switch within reach. The web stop, page heartbeat, feedback checks, and joint limits are not emergency stops and cannot prevent collisions. Preview checks mathematical reach, not tool-tip position or collision-free paths.

Suction is commanded, not measured. On stop or failure it may remain on; release a held disc only when safe. The controller automatically vents suction after 60 seconds, including during a slow or interrupted move, so keep objects low and clear of people. Reset or power loss can also drop a disc.

Automatic patterns, Home, and board movements can collide with the arm or surroundings. The game page and calibration tests do not sense pieces, grip, or placement. Watch every pickup and placement, and stop immediately if a piece is missed.
