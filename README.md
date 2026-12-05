# Willy

Willy is a small desk robot that gets annoyed when I open Instagram, TikTok or YouTube on my phone while I'm supposed to be studying. The longer the app stays open, the angrier he gets: he grumbles, then shouts, then drives around the desk with a siren going. When I close the app, he cheers and calms down.

**Status (2026-12-05):** firmware in progress. Wi-Fi, the phone endpoints, the mood logic and the buzzer sounds compile for the ESP32-C3. The phone side is tested end to end with a laptop stand-in (see below). Parts are on the way, so nothing has run on the robot yet. Face, motors, edge sensors and battery code are next.

## Why I built it

When I study, I keep getting distracted by opening apps that aren't productive, like Instagram, TikTok and YouTube, again and again. I wanted something outside the phone, on my desk, that reacts right away and is hard to ignore. A robot that visibly gets upset is more annoying than a notification (that's the point), and it was a good excuse to build an embedded project from scratch.

Willy only reacts while Do Not Disturb is on, so he doesn't bother me when I'm not studying.

## How it works

```
iPhone (Shortcuts automations) --HTTP over Wi-Fi--> ESP32-C3 (Willy) --> face, buzzer, motors
```

1. iOS has no way for another device to see which app is open. However, the Shortcuts app can run an automation when an app opens or closes, or when Do Not Disturb turns on or off.
2. Each automation sends one web request to Willy: `/focus/on`, `/focus/off`, `/app/open` or `/app/close`.
3. Willy keeps track of both and picks a mood:

| Situation | Mood | Sound |
|---|---|---|
| Do Not Disturb off | Sleeping | silent |
| DND on, no app open | Watching | short blip when DND turns on |
| App open 0 to 10 s | Annoyed | slow "hmmm-phh", 3 s apart |
| App open 10 to 20 s | Angry | "RAAH! RAAH! grrr", 1 to 1.5 s apart |
| App open over 20 s | Furious | nonstop siren |
| App just closed | Happy for 3 s | rising "yay" |

If I reopen an app within 10 minutes, Willy continues from the mood he was in, so closing and reopening the app doesn't reset him. Switching straight from one app to another doesn't calm him down either: he waits 1 s after a close in case another app opens.

The face animations are drawn at the screen's real 128 x 64 resolution: [faces/expressions_anim.gif](faces/expressions_anim.gif). All sounds are in one preview file: [sounds/all_sounds.wav](sounds/all_sounds.wav).

## Hardware

| Part | Use |
|---|---|
| ESP32-C3 SuperMini | Microcontroller with 2.4 GHz Wi-Fi |
| 61.5 mm (2.42 in) 128 x 64 OLED, SSD1309, I2C | Face |
| DRV8833 motor driver + 2 N20 gear motors | Driving |
| 4 TCRT5000 IR sensors | Table-edge detection, one per corner |
| 12 mm passive buzzer + 2N3904 transistor | Sound |
| 500 mAh LiPo + TP4056 charger | Power |

Total parts cost is about $40. The body is 3D printed.

## Try it without the robot

`tools/fake_willy.py` runs on a laptop and answers the phone exactly like the firmware does (same endpoints, same mood logic, same sounds). I used it to set up and test the iPhone automations before the parts arrived.

1. Run `python tools/fake_willy.py`. It prints the laptop's address, for example `http://172.20.10.2:8000`. Add `mute` at the end to run it without sound.
2. Open the **Shortcuts** app (built into iOS; on my phone it's in the Utilities folder) and go to the **Automation** tab. Make these automations with **Run Immediately** on, each with a **Get Contents of URL** action:
   - Do Not Disturb turning on: `http://<address>/focus/on`
   - Do Not Disturb turning off: `http://<address>/focus/off`
   - App opened (pick the apps): `http://<address>/app/open`
   - App closed (same apps): `http://<address>/app/close`
3. Turn on Do Not Disturb and open one of the apps. The terminal prints every request and mood change, and the laptop plays Willy's sounds.

<p>
  <img src="docs/images/shortcuts_app.jpg" alt="The Shortcuts app in the iPhone Utilities folder" width="220">
  <img src="docs/images/shortcuts_automations.jpg" alt="The four automations in the Shortcuts Automation tab: 9 apps closed, 9 apps opened, Do Not Disturb off, Do Not Disturb on, each running Get Contents of URL" width="220">
</p>

My four automations: one for opening and one for closing any of 9 apps, plus Do Not Disturb on and off.

![Terminal output of fake_willy.py while testing with an iPhone](docs/images/fake_willy_terminal.png)

A test run over the phone's hotspot. DND on gives WATCH, opening an app gives ANNOYED, then ANGRY after 10 s and FURIOUS after 20 s. Closing it gives RELIEVED, then WATCH. At 13:31:41 the app was reopened about 2 minutes later, and Willy went straight back to FURIOUS (the 10-minute memory).

The phone and laptop must be on the same network. If a school or office network blocks devices from reaching each other, connect the laptop to the phone's Personal Hotspot instead.

## Build the firmware

Requires [PlatformIO](https://platformio.org/).

1. Copy `include/secrets.example.h` to `include/secrets.h` and add your Wi-Fi details. Willy tries home Wi-Fi first, then the phone's hotspot (with **Maximize Compatibility** on, because the ESP32-C3 only has 2.4 GHz Wi-Fi).
2. Test each part on its own:
   - `pio run -e bench_wifi -t upload -t monitor`: Wi-Fi, endpoints and moods
   - `pio run -e bench_buzzer -t upload -t monitor`: buzzer sweep, every sound, mood sounds
3. Full program: `pio run -e willy -t upload`

The sounds are defined once in `sounds/make_sounds.py`. Running it regenerates the preview WAV and `include/sound_tables.h`, so the robot and the preview always match.

## Limitations

- **Willy only knows when an app opens or closes.** iOS gives Shortcuts nothing about what happens inside an app. Switching tabs, watching Reels or just replying to a message all look the same to Willy.
- **The phone has to tell Willy.** An iPhone does not let other devices see which app is open. The only detailed API (Screen Time) needs a paid Apple Developer account ($99 per year, more than the whole robot), and it reports time per app, not what is on screen.
- **Same network required.** The phone and Willy must be on the same Wi-Fi or hotspot. School networks often block device-to-device traffic or need a sign-in page, which the ESP32 can't complete.
- **It's self-enforced.** I can turn the automations off whenever I want. Willy works because I want him to.
- **Willy has to be reachable.** If he's off, the phone shows a "could not connect" error each time an automation runs.

## What could improve it

- **If iOS allowed it, Willy could track the phone directly.** If a device could subscribe to foreground-app events (or the Screen Time API were free), Willy could connect over Bluetooth Low Energy. That would remove the Wi-Fi, the Shortcuts automations and the network problems, and he would work anywhere.
- **Android port.** Android lets an app read which app is in the foreground (with the user's permission), so a small Android app could send the events over Bluetooth with no automations needed.
- **Excuse button.** A Back Tap shortcut that sends `/app/close` for when I open an app for a good reason.
- **Measured numbers.** Once the robot is built, I'll measure the delay from opening an app to Willy moving, and the battery life.
