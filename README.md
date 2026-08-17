# fpp-plugin-RelayButton ("Press Button for Music")

An FPP 10 plugin: a momentary push-button triggers up to two independent
GPIO relays, each closing for its own configurable hold duration, then
opening again automatically. Every press is logged (with the sequence that
was playing at the time) to a live dashboard, and a daily summary email goes
out once a day - but only on days with at least one press.

## What it does

- **Button in, relays out** - wired entirely through FPP's own native GPIO
  Input Setup page (no custom polling code). The button triggers a Command
  this plugin registers ("Relay Button Trigger"); one press arms both
  relays' independent one-shot hold timers.
- **Dashboard** ("Press Button for Music" in the Content Setup menu) shows
  the currently playing sequence, a countdown for that sequence, a
  countdown until the relays open again, today's press count, an all-time
  press total that persists across reboots, and a log of the day's presses
  (time + sequence).
- **Settings page** ("Relay Button Settings" in the Content Setup menu)
  lets you pick each relay's output pin and hold duration, the daily
  summary send time, an optional override email recipient, and a button to
  reset the all-time press total back to 0.
- **Daily email** reuses FPP's own already-configured outbound mail
  (Settings -> Email) - no separate mail setup needed.

## Requirements

- FPP 10.0 or newer, running on a Raspberry Pi (uses the Pi's 40-pin GPIO
  header via FPP's own `PinCapabilities` layer).
- A momentary push-button and up to two relay modules.
- **Relay polarity**: the plugin assumes an active-low relay board (a LOW
  signal on the GPIO pin energizes/closes the relay; HIGH is idle/open).
  This is the common configuration for cheap 1/2-channel relay boards. If
  your board is active-high, the relays will be closed at idle and open on
  press - swap the two wires on your relay's own power/ground if it has a
  jumper for this, or ask for the polarity to be flipped in
  `src/RelayButtonPlugin.cpp` (`armRelayLocked` / `turnRelayOffLocked` /
  `applyRelayPin`).

## Installing on a brand new Pi/FPP instance

1. In the FPP web UI, go to **Content Setup -> Plugin Manager**.
2. Use the "Enter a pluginInfo.json URL" (or equivalent "install from URL")
   option and point it at this repo (or its `pluginInfo.json` raw URL).
   FPP will clone the repo into `/home/fpp/media/plugins/fpp-plugin-RelayButton`
   and run `scripts/fpp_install.sh`, which builds `libfpp-plugin-RelayButton.so`
   from source against your Pi's own installed FPP source tree (so it always
   matches your specific FPP version/platform) and installs a cron job for
   the daily summary email.
3. FPP loads the plugin automatically once the install script finishes - no
   fppd restart needed.

## Wiring

- **Button**: one leg to a free GPIO pin, the other to ground. No external
  pull-up/pull-down resistor needed - configured as an internal pulled-up
  input below.
- **Relays**: each relay module's signal/IN pin to its own free GPIO output
  pin (see the polarity note above for which state is "closed").

## Configuration (after install)

1. **GPIO Input Setup** (FPP's own page, `gpio.php`) - add an entry for the
   button's pin:
   - Mode: pulled-up input
   - Falling edge action: **Relay Button Trigger**
   (This is the one piece of wiring that lives in FPP's own core config, not
   this plugin's settings page, since it reuses FPP's native GPIO input
   handling.)
2. **Relay Button Settings** page (Content Setup menu) - for each relay:
   - Output pin (dropdown, populated live from your Pi's actual available
     GPIO pins)
   - Hold duration in seconds (default 5)
   - Daily summary send time, 24h `HH:MM` (default `23:55`)
   - Optional summary email override (blank = uses FPP's Settings -> Email
     recipient)
3. Press the button (or use the **Test Press** button on the "Press Button
   for Music" dashboard page) to confirm both relays close and reopen on
   schedule, and that a row appears in the press log.

Pin/hold-duration/email changes take effect immediately - no fppd restart
needed. Changing the button's GPIO Input Setup wiring does need an fppd
restart (or a reboot) to take effect, since FPP only reads that config at
startup.

## Uninstalling

Standard FPP Plugin Manager uninstall - removes the cron job
(`/etc/cron.d/fpp-plugin-RelayButton`) and the plugin's own files. Press
history and settings live under `/home/fpp/media/plugindata/` and
`/home/fpp/media/config/plugin.fpp-plugin-RelayButton` respectively, and
aren't touched by uninstall.
