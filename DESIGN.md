# Ancalor · design rules

Read this before writing any UI code. It follows the same taste as Kinthic: black, achromatic, quiet, original icons.

Ancalor is a presence, not a dashboard. The phone shows that something is alive and listening. Everything else
disappears. If a pixel does not help the person talk to it, it goes.

## One screen

The app is one screen. There are no tabs, no drawer, no home page and no chat history page.

- **Center: the eyes.** The same face language as the ESP32 body, drawn in white on black. The eyes are the status:
  - idle: slow blink, gaze drifts
  - listening: eyes open wider, follow the sound
  - thinking: gaze up and to the side
  - speaking: a subtle pulse that follows the voice's loudness
  - seeing: the eyes narrow and focus, as if looking at something
  - muted: eyes closed
- **Bottom center: one button.** Mic on or off. This is the only permanent control.
- **Top right: one icon.** Settings. It opens a sheet; nothing else does.
- Nothing else is permanent.

What the person never sees in the release app:

- No status words such as "Listening…" or "Thinking…": the eyes say it.
- No chat bubbles, transcript list, timestamps or history.
- No tokens/s, latency, model names, RAM, temperature or any other metadata.
- No badges, counters, banners, splash animation, onboarding carousel or tips.
- No toasts, except for errors (see Errors).

### Optional subtitles

A setting, **off by default**. When on, the last thing Ancalor said appears as one line under the eyes, in secondary
text, and fades out 3 s after it stops speaking. One line only; it never scrolls.

### Seeing

When vision is triggered, the captured frame appears as one rounded image above the button (corner radius 20 dp),
holds while Ancalor answers, then fades. No camera preview is running the rest of the time.

## Debug overlay (engineering only)

Numbers matter to us, so they exist, but never in the release build. In debug builds only, a long press on the eyes
shows one small panel: time from end of speech to first audio, tokens/s, RAM, temperature. In release builds this code is
not compiled in.

## Settings sheet

A sheet from the bottom, at most 6 rows. A row is a label and a control, nothing else: no descriptions under the label
unless a row is truly unclear.

1. Voice
2. Language (Español / English)
3. Subtitles (switch)
4. Body (connect to the ESP32, and show whether it is connected)
5. About (version, licenses and credits)

Swipe down or tap outside to close it. Back closes it too.

## First launch

One screen per permission: one sentence and one white button. For example: "Ancalor needs the mic to hear you. It never
leaves this phone." Then the camera, in the same way. No logo animation, no feature tour.

## Color

Pure black, because the Redmi Note 14 5G screen is OLED: black pixels are off and save battery.

| Role | Value |
| --- | --- |
| Background | `#000000` |
| Sheet / raised surface | `#101010` |
| Pressed / hover | `#1A1A1A` |
| Primary text, eyes, icons | `#F2F2F2` |
| Secondary text | `#A8A8A8` |
| Hairline edge (only where needed) | `#2A2A2A` |
| Primary button fill | `#F2F2F2` with `#111111` ink |
| Error | `#F87171` |

- Achromatic. No accent color, no blue, no gradients, no shadows, no glow.
- `#F87171` is only for errors and destructive actions.
- Define colors once as tokens in one theme file. No hex values anywhere else in the code.
- Text contrast: at least 4.5:1. Check it on the real screen.

## Type

- The system font (Roboto on this phone). Regular and medium weights only.
- Sizes: 14/20 for controls and settings rows, 16/24 for subtitles, 20/26 for the one title in the settings sheet.
- Respect the system font size up to 200%: nothing cut off or overlapping.

## Spacing

- Tokens only: 4, 8, 12, 16, 24, 32, 48 dp. No one-off values.
- Draw edge to edge, then respect safe areas (status bar, gesture bar, camera cutout).
- 24 dp from the screen edges. Gaps inside a group are always smaller than gaps between groups.
- Every touch target is at least 48 × 48 dp, even when the icon is 24 dp.
- Matching corners: a shape inside another has the outer radius minus the gap.

## Icons

Drawn for Ancalor. No Material icon pack, no icon fonts, no emoji, no copies of other icons.

- 24 × 24 viewBox, 1.5 dp line, rounded ends and joins, a single color (the current text color).
- Stored as Android vector drawables in `android/app/src/main/res/drawable/ic_*.xml`.
- The full set (keep it this small): `ic_mic`, `ic_mic_off`, `ic_settings`, `ic_close`, `ic_body`, `ic_body_off`,
  `ic_camera`.
- Every icon has a content description for TalkBack.
- Each one must read clearly at 24 dp on `#000000` and on `#101010`. Check it on the phone, not only in the editor.
- The app icon (launcher) is the one place a tile is allowed. Its design is chosen by me, so ask before making one.

## Motion

- UI transitions: 120–200 ms. The sheet uses a spring, not a fixed curve.
- The eyes animate at 60 fps while something is happening, and drop to 30 fps or less when idle to save battery.
- No animation ever delays a command: the mic button reacts on press, instantly.
- If the system has animations off, the eyes stop moving and show each state as a still shape. Every state must still be
  readable.

## Haptics

- One short tick when the mic turns on or off.
- One short tick when you interrupt it (barge-in).
- Nothing else vibrates.

## Errors

One line of text in `#F87171` above the button, with one action. For example: "Mic blocked. Open settings." It stays
until the problem is fixed or dismissed. It never uses technical words such as "AudioRecord init failed": those go to
the log.

## Performance (the UI must never slow down the brain)

- Jetpack Compose. The eyes are drawn on one `Canvas`, with no bitmaps decoded in each frame.
- No blur, no shaders running all the time, no Lottie.
- The UI thread never waits for the model. All model work runs on its own threads, as defined in `ARCHITECTURE.md`.
- Gate: Phase 3 voice latency, measured inside the app with the eyes animating, must be no worse than in the terminal
  (within 5%). Frame time stays under 16 ms on the phone (measure it with a GPU rendering profile or Macrobenchmark).

## Process

1. Before wiring anything, build the screen with fake states and a button that cycles through them. Install it on the
   phone and send me screenshots of each eye state, the settings sheet, the subtitles and an error. Wait for my "go".
2. Only then connect it to the real pipeline.
3. Every design decision I make gets one line in "Confirmed feedback" below, with the date, so it never comes back.

## Checks before a design step is done

- Zero hex values outside the theme file. Zero icons that do not come from `res/drawable/ic_*.xml`.
- Release build: no debug overlay, no metadata on screen.
- Every touch target is ≥ 48 dp, all text contrast ≥ 4.5:1, nothing breaks at 200% font size.
- Screenshots of every state, taken on the real phone, attached to the step.

## Confirmed feedback

- 2026-12-29: minimal, black, original good icons, no metadata, clean. (Yusef)
- 2026-12-29: approved Phase 5 Step 1 fake-state screenshots (eyes, 7 custom icons, Settings sheet, subtitles, error bar) on Redmi Note 14 5G. (Yusef)
