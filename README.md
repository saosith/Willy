# Willy

A small desk robot that gets upset when I open Instagram, TikTok or YouTube while I'm supposed to be studying, and calms down when I close them.

![Willy's animated expressions](faces/expressions_anim.gif)

**Status (2026-12-05):** The firmware for Wi-Fi, the mood rules and the sounds is written and compiles for the ESP32-C3. I tested the phone side with a laptop pretending to be Willy ([see below](#try-it-without-the-robot)). The parts are still shipping, so nothing has run on the robot itself yet. The face, motor, edge sensor and battery code come next.

## Why I built it

When I study, I keep opening apps that aren't productive, like Instagram, TikTok and YouTube, again and again. A reminder on the phone is easy to swipe away, because it lives on the same screen I'm trying to get away from. So I wanted something outside the phone, sitting on my desk, that reacts the moment I open one of those apps and is hard to ignore. A robot that visibly gets annoyed with me does that better than a notification (which is the whole point). It was also a good excuse to build an embedded project from scratch.

I only want this while I'm studying, so Willy only reacts while Do Not Disturb is on. The rest of the time he sleeps.

## How it works

```
iPhone Shortcuts automation  --(web request over Wi-Fi)-->  Willy (ESP32-C3)  -->  face, sound, motors
```

iPhones don't let other devices see which app is open, so the phone has to tell Willy. The iOS **Shortcuts** app can run an action by itself when an app opens or closes, or when Do Not Disturb turns on or off. Each of those actions sends a short web request to Willy over Wi-Fi (`/app/open`, `/app/close`, `/focus/on`, `/focus/off`), the same kind of request a browser sends when it opens a page.

Willy keeps track of whether Do Not Disturb is on and whether one of the apps is open. The longer an app stays open, the more upset he gets:

| App open for | Mood | Sound |
|---|---|---|
| 0 to 10 s | Annoyed | a slow "hmmm-phh" every 3 s |
| 10 to 20 s | Angry | "RAAH! RAAH! grrr" with 1 to 1.5 s between |
| more than 20 s | Furious | a siren with no breaks |
| (app just closed) | Happy for 3 s | a rising "yay" |

He also remembers his mood for 10 minutes, so closing and quickly reopening the app doesn't reset him. Listen to every sound in [sounds/all_sounds.wav](sounds/all_sounds.wav).

The full explanation, including why those extra rules exist and how the buzzer and edge sensors work, is in **[docs/how-it-works.md](docs/how-it-works.md)**.

## Try it without the robot

Before the parts arrived, I wanted to check that the phone side worked. `tools/fake_willy.py` is a small Python program that pretends to be Willy: it listens for the same four requests, follows the same mood rules, prints every change, and plays Willy's sounds through the laptop speakers.

1. Run `python tools/fake_willy.py`. It prints the laptop's address, for example `http://172.20.10.2:8000`. (Add `mute` at the end to run it without sound.)
2. On the iPhone, open the **Shortcuts** app (on my phone it's in the Utilities folder) and go to the **Automation** tab. Make four automations, turn on **Run Immediately** for each, and give each a **Get Contents of URL** action with the laptop's address:
   - Do Not Disturb turns on: `http://<address>/focus/on`
   - Do Not Disturb turns off: `http://<address>/focus/off`
   - App is opened (pick your apps): `http://<address>/app/open`
   - App is closed (same apps): `http://<address>/app/close`
3. Turn on Do Not Disturb and open one of the apps. The terminal shows each request as it arrives and each mood change.

The phone and laptop have to be on the same network. School and office networks often block devices from reaching each other, so I tested with the laptop connected to my phone's Personal Hotspot.

<p>
  <img src="docs/images/shortcuts_app.jpg" alt="The Shortcuts app in the iPhone Utilities folder" width="220">
  <img src="docs/images/shortcuts_automations.jpg" alt="The four automations in the Shortcuts Automation tab: 9 apps closed, 9 apps opened, Do Not Disturb off, Do Not Disturb on, each running Get Contents of URL" width="220">
</p>

My four automations: one for opening and one for closing any of 9 apps, plus Do Not Disturb on and off.

![Terminal output of fake_willy.py while testing with an iPhone](docs/images/fake_willy_terminal.png)

A test run over the hotspot. Turning on Do Not Disturb wakes Willy up (WATCH). Opening an app makes him ANNOYED, then ANGRY 10 s later and FURIOUS 10 s after that. Closing the app makes him happy (RELIEVED) for 3 s. At 13:31:41 I reopened the app about 2 minutes later, and he went straight back to FURIOUS because of the 10-minute memory.

## Build the firmware

The firmware uses [PlatformIO](https://platformio.org/) with the Arduino framework.

1. Copy `include/secrets.example.h` to `include/secrets.h` and fill in your Wi-Fi. Willy tries home Wi-Fi first and falls back to the phone's hotspot. The ESP32-C3 only has 2.4 GHz Wi-Fi, so on the iPhone turn on **Maximize Compatibility** in the hotspot settings.
2. Test each part on its own first:
   - `pio run -e bench_wifi -t upload -t monitor` connects to Wi-Fi and prints every request and mood change.
   - `pio run -e bench_buzzer -t upload -t monitor` sweeps the buzzer from 500 to 5000 Hz (to find the pitch where it is loudest), then plays every sound.
3. Upload the full program with `pio run -e willy -t upload`.

### Hardware

| Part | What it does |
|---|---|
| ESP32-C3 SuperMini | The microcontroller; has 2.4 GHz Wi-Fi built in |
| 61.5 mm (2.42 in) 128 x 64 OLED (SSD1309, I2C) | The face |
| DRV8833 motor driver + 2 N20 gear motors | Driving |
| 4 TCRT5000 IR sensors | Seeing the table edge, one per corner |
| 12 mm passive buzzer + 2N3904 transistor | Sound |
| 500 mAh LiPo battery + TP4056 charger | Power, charged over USB-C |

The parts cost about $40 in total, and the body is 3D printed.

### Schematic

![Willy main schematic](docs/images/schematic.png)

Full-resolution PDF: [docs/schematic.pdf](docs/schematic.pdf). The firmware's pins (`include/config.h`) follow it:

| ESP32-C3 pin | Connected to |
|---|---|
| GPIO0, 1, 2, 8 | Edge sensors S1 to S4 (LOW = table under the sensor, HIGH = edge) |
| GPIO3 | Buzzer transistor Q1 |
| GPIO4 | Battery voltage through a 100k / 100k divider (reads half the battery voltage) |
| GPIO5, 6 | Motor driver inputs for motor M1 |
| GPIO7, 10 | Motor driver inputs for motor M2 |
| GPIO20, 21 | OLED screen (I2C data and clock) |


## Limitations

The biggest limitation comes from iOS. Shortcuts only tells Willy when an app opens or closes; it says nothing about what I do inside the app. Switching tabs inside Instagram doesn't send anything, so watching Reels and replying to a friend's message look the same to Willy. There is no free way around this on an iPhone. The Screen Time API needs the paid developer account ($99 per year, more than the whole robot), and even that only reports how long each app was used.

Because the phone has to send the messages, Willy and the phone also have to be on the same network. Many school networks block devices from talking to each other or need a sign-in page, which the ESP32 can't complete, so I use my phone's hotspot as a backup. If Willy is switched off, the phone shows a "could not connect" error every time an automation runs.

Finally, the whole system is self-enforced. I can turn the automations off whenever I want, so Willy only works because I want him to.

## What could improve it

If iOS let another device see which app is in the foreground, Willy could track the phone directly. He could connect to the phone over Bluetooth Low Energy instead of Wi-Fi, which would remove the Shortcuts automations and the network problems at the same time, and he would work anywhere I study. With more detail from the phone, he could even react to how long I've been scrolling instead of just how long the app has been open.

Android already allows this: with the user's permission, an app can read which app is in the foreground. So a small Android app could send the events to Willy over Bluetooth with no automations at all.

Smaller ideas for the current version:
- An "excuse" button for when I open an app for a good reason. iPhones can run a shortcut when you double-tap the back of the phone (Back Tap), and that shortcut could send `/app/close`.
- Once the robot is built, I'll measure how long it takes from opening an app to Willy reacting, and how long the battery lasts.

## License

[MIT](LICENSE): you can use, change and share this code, as long as you keep the copyright notice.
