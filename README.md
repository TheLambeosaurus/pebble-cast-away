# Cast Away

Every month, a castaway washes ashore on a tiny island. A spark becomes a campfire, the lean-to grows into a thatched hut, and a curious crab moves in. Watch the survivor build a pier and lash together a raft before setting sail on the final day of the month.

**[Download Cast Away for Pebble (.pbw)](https://github.com/TheLambeosaurus/pebble-cast-away/releases/latest/download/pebble-cast-away.pbw)** · [All releases](https://github.com/TheLambeosaurus/pebble-cast-away/releases)

<p align="center">
  <img src="docs/cast-away.gif" width="300" alt="A supply plane flies over the island and drops a crate by parachute.">
</p>

A wrist flick calls a supply plane. This recording shows the island on day 24 at sunset. Captured on the Pebble Time 2 emulator.

| First week | Night at camp | Ready to leave |
| --- | --- | --- |
| <img alt="Day six with a palm shelter" width="200" src="docs/screenshots/shelter.png"> | <img alt="Day nineteen with a signal flag and a glowing cabin" width="200" src="docs/screenshots/moonlight.png"> | <img alt="Day twenty-four with crops and a raft" width="200" src="docs/screenshots/sunset.png"> |

The watch shows a 12-hour clock with AM or PM, the date and battery level. The line under the daily journal shows how far through the month you are. Install midway through a month and you'll join the story in progress. The last day adapts to February and leap years. The island starts over on the first of each month.

Watch for the survivor to wave and a parachute to deliver a crate. This animation lasts about 12 seconds and respects Quiet Time. The island otherwise updates at minute intervals. Sky colors follow local clock hours, with dawn at 6 AM, day at 8 AM, dusk at 5 PM and night at 8 PM.

All art is drawn on the watch. No connection, phone app, location or network access is required after installation.

## Build and try

With the Pebble SDK installed, run these commands from the project directory.

```sh
pebble build
pebble install --emulator emery
pebble emu-tap --emulator emery
```

The package is `build/pebble-cast-away.pbw`. Open it on a paired phone using the Pebble app. The project targets aplite, basalt, chalk, diorite, emery, flint and gabbro.

For a preview at another point in the story, run a build with optional overrides. Run a plain build again to restore the actual date and time.

```sh
ISLAND_DEBUG="DEBUG_DAY=29 DEBUG_HOUR=17" pebble build
pebble install --emulator emery
pebble screenshot --emulator emery --scale 4 --no-open preview.png
pebble build
```

The gallery uses emulator screenshots with date and hour overrides.

| Last day | Monochrome |
| --- | --- |
| <img alt="Castaway boarding the raft" width="200" src="docs/screenshots/escape.png"> | <img alt="Dithered black and white island on original Pebble" width="144" src="docs/screenshots/mono.png"> |
