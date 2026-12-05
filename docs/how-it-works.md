# How Willy works

This page explains the design in detail. For setup and the short version, see the [README](../README.md).

## Getting the information off the phone

The obvious design would be for Willy to ask my phone which app is open. However, iPhones don't let any other device see that, and the official Screen Time API needs a paid Apple developer account. So I used the **Shortcuts** app that comes with iOS instead. Shortcuts can run an *automation*, which is a small action that starts by itself when something happens on the phone, for example "when Instagram opens, do this".

The action I use is **Get Contents of URL**. It does the same thing a web browser does when you open a page: it sends a short request to an address. The address belongs to Willy on the Wi-Fi network, so the phone is effectively saying "Instagram just opened" to him. I set up four automations:

| When this happens on the phone | The phone sends Willy |
|---|---|
| Do Not Disturb turns on | `/focus/on` |
| Do Not Disturb turns off | `/focus/off` |
| One of my chosen apps opens | `/app/open` |
| One of those apps closes | `/app/close` |

Willy runs a small web server on the ESP32-C3, so he can receive these requests like a tiny website would. He tries my home Wi-Fi first, and if that fails after 10 s he joins my phone's hotspot instead, where he always uses the same address (`172.20.10.12`).

## Deciding how upset to be

From those messages, Willy keeps track of two things: whether Do Not Disturb is on, and whether one of the apps is open. If Do Not Disturb is off, he sleeps no matter what. If it is on and no app is open, he is awake and watching. When an app opens, he starts a timer, and his mood depends on how long the app has been open:

| App open for | Mood | Sound |
|---|---|---|
| 0 to 10 s | Annoyed | a slow "hmmm-phh" every 3 s |
| 10 to 20 s | Angry | "RAAH! RAAH! grrr" with 1 to 1.5 s between |
| more than 20 s | Furious | a siren with no breaks |
| (app just closed) | Happy for 3 s, then back to watching | a rising "yay" |

Two cases needed extra rules.

The first is switching straight from one app to another, for example Instagram to TikTok. iOS sends "closed" for Instagram and "opened" for TikTok at almost the same moment, and the close can arrive last. If Willy reacted to that close right away, he would calm down even though I'm still scrolling. So after an app closes, he waits 1 s before calming down, and if another app opens in that time he just stays upset.

The second is resetting him on purpose. Without a rule, I could close the app every 9 s and reopen it, and Willy would never get past annoyed. So he remembers how long the app had been open. If I reopen an app within 10 minutes, he continues from where he stopped: if he was furious, he is furious again right away. The time the app was closed doesn't count against me, and turning Do Not Disturb off clears his memory.

## Face

The face is a 61.5 mm (2.42 in) OLED screen with 128 x 64 pixels. Instead of storing pictures, the ESP32 will draw each face from simple shapes (rounded rectangles for the eyes, arcs for the mouths) about 20 times per second. That is what lets him blink, look around and shake when he is furious. The face code is next on my list; the mock-ups in [faces/expressions_anim.gif](../faces/expressions_anim.gif) show every expression at the screen's real resolution, drawn by `faces/draw_faces.py` with the same kinds of shapes.

## Sound

The sound comes from a passive buzzer. A passive buzzer only makes a sound while the ESP32 switches its pin on and off quickly, and the switching rate sets the pitch: switching 2000 times per second gives a 2000 Hz tone. Because of this it can only play one pitch at a time, so every sound is written as a list of steps: a starting pitch, an ending pitch and a duration. For example, the furious siren slides from 1500 Hz up to 3000 Hz in 0.25 s and back down, and repeats with no gap.

The ESP32 updates the pitch every 10 ms while the rest of the program keeps running, so Willy can make noise and react to the phone at the same time. The buzzer needs about 75 mA, more than an ESP32 pin can supply, so the pin switches a 2N3904 transistor that switches the buzzer.

All sounds are defined once in `sounds/make_sounds.py`. Running it rebuilds both the preview ([sounds/all_sounds.wav](../sounds/all_sounds.wav)) and the table the firmware plays from (`include/sound_tables.h`), so the preview always matches the robot.

## Driving (planned)

When he gets angry, Willy will drive around in random curves on two small gear motors. To keep him from driving off the desk, there is an infrared sensor at each corner pointing down. Normally the IR light bounces off the table back into the sensor. Past the edge there is nothing to bounce off, so the sensor stops seeing its light, and Willy backs away from that corner. This part is not written yet.

## Wiring

The full schematic is in [schematic.pdf](schematic.pdf). The pins used in the firmware (`include/config.h`) follow it:

| ESP32-C3 pin | Connected to |
|---|---|
| GPIO0, 1, 2, 8 | Edge sensors S1 to S4 (LOW = table under the sensor, HIGH = edge) |
| GPIO3 | Buzzer transistor Q1 |
| GPIO4 | Battery voltage through a 100k / 100k divider (reads half the battery voltage) |
| GPIO5, 6 | Motor driver inputs for motor M1 |
| GPIO7, 10 | Motor driver inputs for motor M2 |
| GPIO20, 21 | OLED screen (I2C data and clock) |

## Code layout

| File | What it does |
|---|---|
| `src/brain.cpp` | The mood rules above. Plain logic with no hardware, so it is easy to test |
| `src/net.cpp` | Joins Wi-Fi (home, then hotspot) and answers the phone's requests |
| `src/sound.cpp` | Plays the sound tables and picks the sound for each mood |
| `src/main.cpp` | The full program: runs every part about every 10 ms without waiting on any of them |
| `src/bench/` | Small test programs, one per part |
| `include/config.h` | Every pin, timing and threshold in one place |
| `tools/fake_willy.py` | The laptop version of Willy for testing the phone side |
