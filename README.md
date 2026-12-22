# Pulse Timer

Pulse Timer will be the gym timer in the Pulse family: a fresh rewrite of the gym clock app that runs on a Windows
tablet in the gym today. **No code yet.** This page sets out the scope; work starts when it's asked for.

| App | What it runs on |
|---|---|
| [Pulse Run](https://github.com/jackxuhong/pulse-run) | Treadmill console (Android) |
| [Pulse Ride](https://github.com/jackxuhong/pulse-ride) | Exercise bike tablet (Windows) |
| **Pulse Timer** | Gym timer (Windows) |
| [Pulse Hub](https://github.com/jackxuhong/pulse-hub) | Home server: profiles, history, reports, live data |

## Scope

**Same platform.** A native Windows app for the existing tablet (Windows 8.1, touch screen), staying a thin app
until the hardware is replaced. History and reports live on Pulse Hub.

**Replicate what the current gym clock does**, written fresh:

- A large clock, and interval and round timers built from work and rest plans.
- Laps and rounds counted as you go.
- Lifts logged by exercise and set.
- Profiles with a built-in Guest, and the app's languages.
- Layouts worked out from the real screen size, and the Pulse look: amber on black and dark slate, the same palette
  as Pulse Run and Pulse Ride.

**Built in from the start (the hub design):**

- People come from Pulse Hub (`GET /api/v1/profiles`) and are cached on the tablet, so it works offline. Guests and
  people kept on the tablet only never sync on their own.
- Finished sessions are saved locally and sent to the hub (`POST /api/v1/workouts`) as `pulse.workout/1` records,
  from an outbox that waits for the hub. Existing history on the tablet can go up the same way as a backfill.
- Live data to the hub's MQTT broker for Home Assistant (time left, round, what's next).
- The [record](https://github.com/jackxuhong/pulse-home/blob/main/architecture/workout-record.md) and
  [API](https://github.com/jackxuhong/pulse-home/blob/main/architecture/api.md) are described in Pulse Home;
  a session uses `"app": "pulse-timer"`, `"activity": "timer"`, and a `timer` block with the plan, rounds, laps and
  lifts in place of `treadmill`.

**Not in scope yet:** heart rate (none today), coaching, any cloud service.

## Licence

MIT. See [LICENSE](LICENSE).
