# Pulse Timer: notes for AI agents

The gym timer of the Pulse family: one small native exe (C++17, Win32, Direct2D) for a Windows 8.1 touch tablet with a
slow 32-bit Atom. Ported from [GymClock](https://github.com/jackxuhong/gym_clock) with its history. See
[README.md](README.md) for what it does. People and workouts go through
Pulse Hub; its exercise library and MQTT live data aren't built yet.

## Shared documents

This repo is one of the `pulse-*` apps. Documents that more than one of them depends on live in
[pulse-home](https://github.com/jackxuhong/pulse-home), normally cloned beside this repo at `../pulse-home`. Read them
there before changing anything that crosses repos:

- `architecture/overview.md`: how the apps fit together; `decisions.md`: why
- `architecture/api.md`: every hub API call
- `architecture/workout-record.md`: the `pulse.workout/1` format
- `architecture/device-integration.md`: people, outbox, clock correction, MQTT topics
- `requirements/`: what each app must do, and `open-items.md` for known gaps
- `operations/`: install, upgrade, back up, release

Keep it that way:

- **Don't add shared documents or copies of them here.** Put them in pulse-home and link to them. Only what this app
  alone needs belongs in this repo.
- A change to the API, the workout record or live data goes into pulse-home first, then the hub, then the device apps.
- This repo is public: no real names, workout data, passwords or home-network addresses, in tests and examples too.

## Layout

- `src/engine.h`: timers and strength sessions, no Windows calls. `src/exercises.h`: the built-in exercises.
- `src/store.cpp`: everything saved in `Data\`, as text files. `src/i18n.cpp` and `lang/`: every visible string.
- `src/hub.cpp`: the hub's people and the workout records; `src/http.cpp`, `src/json.h` under it. When to ask, and every
  file, is `main.cpp`'s ("talking to the hub"), on the main thread; the other thread only does the request.
- `src/main.cpp`: screens, touch, sound, speech. `src/update.cpp`: updates from this repo's GitHub Releases.
- `src/selftest.cpp`: the checks. `installer/`, `package.cmd`, `bump.cmd`: see [docs/RELEASING.md](docs/RELEASING.md).

## Commands

It builds only on Windows, with VS 2022 Build Tools:

```
build.cmd      builds build\pulsetimer.exe and runs the self-checks
package.cmd    the same, then makes the zip in dist\
```

On another system, open a pull request: CI builds it, runs the checks, tries the installer, sends workouts to a real
Pulse Hub (`installer/test-hub.ps1`), and attaches the zip and a
picture of each screen in both languages as **pulse-timer**. Look at the pictures after changing a screen.

## Rules for changes

- It must run on Windows 8.1, 32-bit, using only what comes with Windows. No runtime, framework or new dependency.
- It must work fully offline. Save on the tablet first; the hub comes after, and never holds up a workout.
- Never lose data: files are written to a temp file and swapped in. Keep reading every older format of `Data\`.
- Text goes in both `lang/en.txt` and `lang/zh-Hans.txt`. Weights are saved in kg.
- Keep each file's line endings: the `.cmd` files are CRLF.
- Say clearly when something hasn't been tried on the real tablet. CI can't test sound, speech or touch.
