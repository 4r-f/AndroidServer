# Battery protection (AccA-like)

`battery-guard` is a small shell daemon that limits charging using Samsung's `batt_slate_mode` sysfs node.

## Install

```sh
install -Dm755 src/scripts/battery-guard /usr/local/bin/battery-guard
install -Dm644 src/scripts/battery-guard.conf.example /etc/battery-guard.conf
```

`/etc/rc.minimal` already starts it through a supervisor if `/usr/local/bin/battery-guard` exists.

## Configuration

`/etc/battery-guard.conf`:

```ini
STOP=80
RESUME=75
TEMP_STOP=45
TEMP_RESUME=40
```

- `STOP`: stop charging at or above this percentage.
- `RESUME`: allow charging at or below this percentage.
- `TEMP_STOP`: stop charging if the battery reaches this temperature (°C).
- `TEMP_RESUME`: allow charging again below this temperature, if the capacity condition also allows it.

After editing, restart the guard:

```sh
killall battery-guard
# the rc supervisor restarts it
```

## How it works

The daemon polls every 30 seconds:

```text
capacity = /sys/class/power_supply/battery/capacity
temp     = /sys/class/power_supply/battery/temp       (0.1 °C)
state    = /sys/class/power_supply/battery/batt_slate_mode
```

- `capacity >= STOP` or `temp >= TEMP_STOP` → write `1` to `batt_slate_mode`.
- `capacity <= RESUME` and temperature is safe → write `0`.
- Between `RESUME` and `STOP`, the current state is kept.

Log: `/var/log/battery-guard.log`.

## Dashboard

The Power page shows:

```text
Battery protection: 80% → 75% · charging stopped
```

and a **Toggle Protection** button. The toggle writes/removes `/run/battery-guard.off`; while present, the guard allows charging.

## Field notes and caveats

- `batt_slate_mode` is a **vendor-specific Samsung node**, not a standard Linux power-supply API.
- On some units, re-enabling charging after a long stop may require unplugging/replugging the charger. Test this on your own device before relying on it unattended.
- If the phone is above `STOP` when protection is enabled, it will stop charging immediately and discharge to `RESUME` before charging again. This is expected.
- A weak 500 mA charger may not cover the phone's idle load; the battery can still discharge while plugged in. Use a **1.5–2 A** charger for reliable cycling.
- Temperature thresholds use the battery temperature node; they are not a certified safety controller.
- The guard does not replace a BMS. Do not leave the device unattended in unusual conditions.

## Suggested verification

1. Plug into a known-good charger.
2. Let capacity drop below `RESUME` (or temporarily set `STOP=95`, `RESUME=94` for a quick test).
3. Watch:

   ```sh
   watch -n 5 'cat /sys/class/power_supply/battery/{capacity,status,batt_slate_mode}'
   ```

4. Confirm the charger stops at `STOP` and resumes at `RESUME`.
