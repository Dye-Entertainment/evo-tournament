# Evo Tournament

A fast arena deathmatch shooter built on the [evogine](https://github.com/Dye-Entertainment/evogine)
engine (included as a git submodule). It's an original game in the classic arena-shooter style:
double jumps, dodges, wall runs, jump pads, power-up control and bots that hunt you through four
multi-level arenas, in two game modes: Free for All and Infected. It runs natively on Linux and
in the browser.

## Play

- **Browser:** open the GitHub Pages site for this repository. Pick a game mode and an arena, then click
  **Instant Action** to play against bots, or **Host Online Match** to play with friends.
- **Linux:** `make run` (see *Building*).

### Controls

These are the default keys. Every action can be rebound under *Controls* in the main menu or the
pause menu: click a binding, then press the new key or mouse button (Esc cancels, Backspace
clears it). Each action takes up to two inputs, and the bindings are saved with the other
options. The touch controls always use the default keys.

| Action | Keys |
| --- | --- |
| Move | WASD / arrow keys |
| Aim / fire | Mouse / left click |
| Jump, double jump | Space (press again in the air) |
| Dodge | Double-tap a direction, or Shift |
| Sprint (as the Maw) | Shift, burning stamina (see *The Maw* power-up) |
| Wall run | Jump alongside a wall while holding forward; Space kicks off it |
| Weapons | 1–0, mouse wheel, Q for the last weapon. 4 to 0 each hold two or three weapons: press again to cycle |
| Reload | R (an empty gun reloads by itself) |
| Melee finisher | T or middle mouse button: a finisher at arm's length (pick it in the main menu) |
| Throw grenade | G or right click |
| Place proximity mine | F |
| Emotes | Z Disco, X Chicken, C Flex, V Point and laugh, B Wave, N Play dead; E for a random one |
| Scoreboard | Tab |
| Menu | Esc (in the browser, Esc releases the mouse and opens the menu) |
| Console | ` (the key left of 1); Enter runs a command, Esc or ` closes it |

### Console

Press ` to open the console. Commands (host or offline only, since the bots run there):

- `ai_model <name>`: every bot plays as that model: `trooper`, `bolt`, `sirclank`, `zorp`,
  `rattles` or `gillian` (the secret one works here, unlocked or not). `ai_model random` goes
  back to a mix.
- `ai_pause` toggles the bots freezing in place (or `ai_pause on` / `ai_pause off`). Paused bots
  stand still and do nothing, but can still be shot.
- `help` lists the commands; `clear` wipes the console. `bot_model` and `bot_pause` work too.

On phones and tablets the browser version shows touch controls: drag on the left side to move
(flick the stick twice for a dodge), swipe on the right side to aim, and use the FIRE, JUMP,
DODGE, GREN, MINE, STAB, weapon 1–0, SCORES, EMOTE and pause buttons. Tap **PLAY** (or the arena) to start; aim speed follows
the *Mouse sensitivity* option. Joining by typing a code needs a keyboard, but invite links
(`?join=CODE`) work. Add `?touch=1` or `?touch=0` to the address to force the touch controls on
or off.

### Weapons and pickups

**Ammo is endless.** Every gun has a magazine, shown as `ammo / magazine` on the HUD. Press R
to reload, or just keep firing: an empty gun reloads by itself. Switching weapons cancels a
reload. The stronger the gun, the smaller the magazine and the longer the reload: the Pulse
Rifle holds 30 and reloads in 1.2 seconds, the Rail Lance holds 3 and takes 2.6, and the
Singularity and Gazer Eye hold a single shot and take 4 to 4.5 seconds. There are no ammo
packs in the arenas; picking up a gun you already have refills its magazine. Every gun has
its own reload animation: magazines drop out and get slapped in, rounds are thumbed in one by
one, power cells are swapped and glow up, and the silly guns get a fresh banana, chicken,
bowling ball or anvil fed in by hand. Other players are seen reloading too.

Every time you spawn you get the Pulse Rifle plus two other guns picked at random (any of
them, sky-only guns included), with the random one in your hands.

- **Pulse Rifle**: rapid hitscan rifle. You always spawn with it.
- **Nova Launcher**: slow plasma orbs with splash damage and knockback. Useful for
  rocket-jumping (you take reduced self-damage).
- **Rail Lance**: a slow-firing, hard-hitting beam. Headshots deal 1.75× damage.
- **Scattergun**: twelve hitscan pellets per shot. Devastating up close, useless at range.
  A point-blank kill blows the target apart.
- **Dubstep Gun**: hold fire to play a wobbling beam on someone. Keep it on them for about a
  second without a break (the meter under the crosshair fills) and they're locked: they drop
  everything and dance to the music, then go off like a bomb when the bass drops, taking anyone
  nearby with them. Your target sees a LOCKED ON warning and can break the lock by getting out
  of sight. The beam is fat and forgiving: anyone within a couple of metres of your aim counts.
- **Banana Peel Mortar** (6): a stubby yellow tube that lobs banana peels. A peel that hits
  someone takes their feet out from under them; one that lands lies on the floor for 30
  seconds waiting for someone to step on it (you too, once you've walked away from it). Whoever
  slips goes flat on their back, flailing and spinning, and skids helplessly along the way
  they were going for about a second and a half. That hurts a little, and skidding into
  someone else knocks them over too: dominoes. Slip someone into lava or the Maw and the frag
  is yours. You can have ten peels down at once.
- **Cricket**: a comically small pistol that fires a tiny pellet with an enormous blast. It
  throws whoever it hits across the arena, and its recoil throws you backwards too. It sits on
  the highest perch in every arena.
- **Grav Lifter** (8): a slow lavender orb. Everyone near where it bursts floats helplessly
  upward for a couple of seconds, then gets slammed back down. The landing hurts by how far
  they fell, and floating targets are easy to hit on the way.
- **Singularity** (8, press again): lobs a black hole. Where it lands it pulls everyone within
  13 metres in for three seconds, grinds up whoever reaches the core, then collapses with a bang.
- **Shrink Ray** (9): shrinks the target to 40% for six seconds. Shrunk players are hard to hit
  but deal half damage, and anyone full-sized who steps or lands on them squashes them flat.
- **Freeze Ray** (9, press again): freezes the target in ice for 2.5 seconds. They can't move,
  shoot or throw, and any solid hit (20 damage or more) shatters them.
- **Switcheroo** (0): swaps places, and momentum, with whoever you hit. Handy for putting
  someone in the lava or in front of the Maw.
- **Cluckbuster** (0, press again): launches exploding chickens that home in on the nearest
  enemy in front of them.
- **Melee finisher** (T or middle mouse button): a lunging swing. Catch someone at arm's
  length and it turns into a finisher: both of you are locked into its animation, nothing can
  interrupt it, and you can't be hurt until it ends. Then they die. Pick yours in the main menu,
  next to the character:
  - **Lightsaber**: four slashes take off both arms and both legs, the torso drops, then a
    final cut.
  - **Rectifier**: a probe with a glowing bulb and a red tongue, jabbed up their behind. They
    clutch their backside while the fuse fizzes, then blast off into the sky spinning and
    trailing sparks, and burst into fireworks.
  - **Air pump**: a hose goes in their mouth and five strokes of the pump blow them up like a
    balloon until they pop.
  A swing that misses is just a swing, with no protection.
- **Grenades** (G or right click): you spawn with two and can carry four. They bounce, roll
  and burst after about 2.4 seconds, blinking faster as the fuse runs down. The blast is big
  (six metres) and a near hit kills outright.
- **Proximity mines** (F): you spawn with one and can carry three. A mine sticks to whatever
  it lands on, arms after 0.7 seconds, and goes off when an enemy comes within 2.6 metres,
  which is usually fatal. Your own mines show a green light, everyone else's red. Each player
  can have three mines out at once; placing a fourth removes the oldest. Explosions set off
  nearby grenades and mines.
- Health, Mega Health and Armor respawn on timers. Controlling them is half the
  game.

### Sky drops

Every 6 to 11 seconds something falls out of the sky at a random spot. It sits there for 30
seconds, blinking before it vanishes.

- **Gun crates** are wooden crates on parachutes, with a hologram of the gun inside.
- **Power-ups** (about two drops in three) look nothing like them: a glowing orb with the
  power's emblem inside, sitting on a pillar of coloured light that reaches the sky, with a
  ring of runes on the floor. A ★ marker with the power's name and distance shows on your
  screen wherever it is, even through walls. Run through the ring to grab it.

Crates are the only way to get the sky-only guns apart from spawning with them.

Sky-only guns (each shares a key with an ordinary gun; press the key again to toggle):

- **Strike Cannon** (4, press again): fires a bowling ball that rolls along the floor and
  bowls over anyone in its way. It keeps going through them until it slows down. STRIKE!
- **Beezooka** (5, press again): every shot lets loose a swarm of five angry bees. They wobble
  about, home in on whoever is nearest, and sting.
- **Anvil Caller** (6, press again): drops a one-ton anvil from the sky onto wherever you
  point. Aim at someone, or close to them, and it locks on: the anvil appears over them and
  drifts after them as it falls, a bit slower than they can run. A red ring marks the spot, so
  the victim can keep moving to get away. A direct hit kills instantly, and the landing hurts
  anyone nearby.
- **Poultry Ray** (7, press again): turns the target into a chicken for seven seconds. A
  chicken can't shoot, throw, dodge or wall run, and dies to any hit at all.
- **Titan**: you grow to more than twice your size and move faster. You take a fifth of the
  damage and stomp flat anyone you walk over. Jump and land near people for a ground pound
  that flattens everyone within five metres.
- **Rampage**: you run twice as fast, take half damage, and splatter anyone you run into, as
  long as you're moving.
- **Overkill**: every hit from any weapon is a kill shot.
- **Laser Eyes**: your eyes glow green and a deadly beam shoots from them along wherever
  you're looking, about once a second. It kills the first person it hits; a faint sight line
  shows everyone where you're staring.
- **Glutton**: everyone within 14 metres is dragged towards you and swallowed whole. Every
  meal heals you by 50.
- **Meteor Boots**: moon jumps, and any landing from a real jump makes a huge burning crater
  that kills anyone around you. You're immune to your own crater.
- **The Maw**: you become the Maw for 15 seconds. You're a huge serpent with a chase camera
  behind your head; you move a third faster, take a third of the damage, and eat anyone in
  front of your jaws. Hold Shift to sprint even faster; that burns the stamina bar under the
  power-up timer, and if you run it dry you're winded until it refills a little. You can't
  shoot, throw, stab, dodge or wall run. The arena's own Maw slinks away while you're it, and
  nobody else can pick this power-up up until you're done. If you're killed as the Maw, the
  power-up drops where you fell for someone else to grab.

### Hazards

Every arena has environmental hazards. If someone knocked you into one in the last four
seconds, they get the frag; otherwise it counts as a suicide.

- **Lava pits** are sunk into the floor. They burn very fast, you have to jump to climb out,
  and you keep burning for a moment after you do.
- **Spike traps** are floor plates that fire every 2.8 seconds. The plate glows red and the
  tips rattle just before the spikes shoot up for 90 damage and toss you in the air.
- **The Maw** is a huge serpent that slithers around the ground floor. It hunts anyone it
  can see within about 25 metres, nearly as fast as you can run; when you're in front of its
  head it rears up, gapes and snaps shut, eating anyone in reach. It gives up on prey it
  can't catch after a while. Get up high to escape it. It can be killed, but it has 1500
  health (a bar shows what's left once it's hurt). Its whole body can be shot, head to tail,
  and every hit shows a hit marker. Every hit enrages it: it roars
  and charges whoever hit it last at twice its normal speed, wherever they are, for eight
  seconds. A slain Maw drops the Maw power-up, and a fresh one turns up about half a minute
  later. It doesn't stay
  forever: every
  half minute or so it sinks into a gate in the floor (or vanishes in a puff of smoke), and
  a little later it comes back somewhere else. There's only ever one Maw out at a time.

### Monsters

Every monster can be shot, blown up, cut with the blade or killed with a power-up. When one
gets hurt it turns on whoever hurt it last.

Monsters come through purple gates in the floor, or pop out of a puff of smoke, at random
spots every few seconds. After half a minute or so they leave the same way. They attack
everyone. Shoot them, or blow them up, before they get you. A monster kill counts as a
suicide unless someone knocked you into it in the last four seconds.

- **Gazer**: a floating eyeball. It stares at you, its iris turning red and a thin targeting
  beam thickening, and after about a second it fires a disintegrating ray for 75 damage.
  Break line of sight to dodge.
- **Boomers**: little walking bombs that come in packs of three. They run at the nearest
  player, swell up and flash when they get close, then explode. Shoot them from a distance;
  they go off when they die, too.
- **Thumper**: a big cube of green jelly. It crouches, leaps high in an arc at you, and
  flattens anyone it lands on. The shockwave hurts out to seven metres. It takes a lot of
  killing.

Monsters you kill with a blast or shot are on you: a Boomer you pop takes its neighbours
with it, and anyone it kills counts as your frag.

### Monster guns

Kill a monster and it leaves its gun behind, hovering where it died in a glow of the
monster's colour. Each one looks like the monster it came from and works the way that
monster attacks:

- **Gazer Eye** (7, press until selected): an eyeball on a stick. Pull the trigger and it
  charges for 0.7 seconds, showing a thin red line, then fires a disintegrating ray along
  wherever you're looking. The ray goes straight through people and kills everyone in line,
  up to the first wall.
- **Boomer Pack** (5): a little Boomer with a handle. It lets loose a walking bomb that
  lands, runs at the nearest enemy, lights its fuse up close and explodes.
- **Thumper Cannon** (4): a small jelly cube with googly eyes. It fires a jelly cube that
  crushes everything where it lands, then leaps at the nearest enemy and does it again, three
  landings in all.

Monster guns never turn up in a spawn loadout or a sky crate. You only get them from monsters.

### Game modes

Pick one in the main menu; online, the host's choice applies.

- **Free for All**: everyone for themselves. First to the frag limit wins.
- **Infected**: picking it also picks Quarantine, the big map, though you can play it
  anywhere. Everyone starts as a survivor. After eight seconds one random player becomes
  **patient zero**: a zombie.
  - **Zombies:** they're 15% faster than survivors and have 150 health (more than a
    survivor). They have no guns, grenades, mines or blade, and can't pick up guns or
    power-ups.
  - **Touch:** one touch from a zombie turns a survivor into a zombie where they stand, and
    counts as a frag for the zombie.
  - **Vomit:** the fire button vomits. It's a lobbed glob that splatters and slows every
    survivor in the puddle to about half speed for two seconds.
  - **Killing zombies:** survivors can shoot them, but they come back four seconds later,
    as far from the survivors as the map allows.
  - **No teamkills:** survivors can't hurt each other, and zombies can't hurt each other.
  - **Dying:** only zombies spread the infection. A survivor who dies to a monster, a hazard
    or the Maw comes back as a survivor.
  - **Winning:** the survivors win the round by holding out for four minutes; the zombies
    win by turning everyone. A new round starts after ten seconds.
  - **HUD:** it shows how many survivors and infected there are, and zombies are marked on
    the scoreboard.
  - **Bot zombies:** they sense survivors within about 35 metres, and further and further as
    the clock runs down. Near the end there's nowhere left to hide.

### Arenas

Pick one in the main menu; the menu backdrop shows it. Online, the host's choice applies.
All of them are enlarged by a third horizontally (heights are unchanged, so every jump still
works).

- **Bastion**: a sunset fortress. A central keep holds the Rail Lance, the Mega Health sits
  on the bridge above it, and jump pads throw you up to the north and south decks. Higher
  still, the crown floats 12 m above the keep with the Cricket on it (launch pads beside the
  keep and on balconies off the bridge), and each wing has a watchtower reached by a pad.
- **Foundry**: a closed forge hall with molten channels. The Mega Health is on the raised
  crucible in the middle; a catwalk ring at 5 m (stairs east and west, jump pads north and
  south) holds the Rail Lance and Armor. A crane gantry spans the hall at 10 m with a cage
  over the crucible holding the Cricket; pads at the back of the catwalk and on the floor
  north and south of the crucible throw you up to it.
- **Frostspire**: an open snowfield under a starry night sky. Two ice towers are joined by a
  narrow sky bridge with the Rail Lance in the middle; the Mega Health is on the ground
  below it. Pads on the towers launch you onto the tops of the 11 m ice monoliths, where
  the Crickets are.
- **Quarantine**: a big walled-off town at a sickly dusk, about 160 m across (nearly twice
  the size of the others). It's a grid of streets around a plaza with an abandoned army
  checkpoint and a monument holding the Mega Health. Two blocks are split by alleys. Launch
  pads in the streets throw you onto the four corner towers (Armor and Rail Lances up there)
  and four mid-sized rooftops; you get down by stepping off. Two Maws roam the edge of town.
  Made for Infected.

### Blood and gore

Hits spray blood that splatters floors and walls, and kills burst players into chunks,
limbs and armor plates (headshots take the head off). Turn it off with **Blood and gore**
under *Options*; hits then throw sparks and kills only scatter armor.

## Multiplayer

The host is authoritative:

- The host simulates combat, pickups, projectiles and bots.
- Each client moves its own player locally for responsive controls and sends its state to
  the host at 30 Hz.
- Fire requests are validated by the host (rate of fire, ammo, origin distance).
- The host sends snapshots at 20 Hz. Game events (kills, shots, explosions, pickups) are
  repeated in every snapshot for one second and de-duplicated by sequence number, so
  unreliable transports don't lose them.
- Up to 12 players. Bots fill the empty slots, and a bot leaves when a human joins a
  full match.

There are two transports with the same game protocol:

- **Browser:** WebRTC data channels via [PeerJS](https://peerjs.com). The host's browser
  registers a short room code on the public PeerJS broker. Friends join with the code or
  the invite link (`?join=CODE`), shown in the Esc menu while hosting. The broker is only
  used to set up the connection; game traffic goes peer-to-peer. A few strict NATs block
  direct WebRTC; that would need a TURN server, which isn't configured.
- **Native:** plain UDP. The default port is 27777; friends join with `your-ip:27777`.

The browser and native versions can't play together; they use different transports.

## Building

Requirements: clang, CMake ≥ 3.28, Ninja. For the web build, also
[emsdk](https://emscripten.org/docs/getting_started/downloads.html) (in `~/emsdk` or `$EMSDK`).

```sh
git clone --recursive git@github.com:Dye-Entertainment/evo-tournament.git
cd evo-tournament
make evogen     # once per engine update: builds the engine's code generator
make linux      # native build -> build-linux/Release/evo-tournament
make test       # headless bot simulation + UDP loopback multiplayer test
make web        # emscripten build -> build-web/
make pages      # web build packaged into ./site for GitHub Pages
```

To try the web build locally, serve `site/` (for example `python3 -m http.server -d site`)
and open it in a browser.

`make test` simulates eight bots for five minutes on every arena and fails if bots get stuck,
end up inside geometry or never reach the high ground.

For screenshots, `EVO_PREVIEW="x y z yaw pitch"` hides the main menu and holds the backdrop
camera at that spot (yaw 0 looks along +z, positive pitch looks up).

Engine fixes that this game needs live in `patches/`. CMake applies them to the submodule
automatically; see `patches/README.md`.

## Graphics

The art comes from [OpenGameArt.org](https://opengameart.org), all of it CC0; the authors are
listed in `resources/CREDITS.md`. `tools/import_art.py` downloads it and converts it into
`resources/` (it needs ImageMagick; downloads are cached in `.cache/art`):

- **Characters** (`resources/characters/`): Irondust's Sci-fi Soldier (one body, three skins and
  three helmets) and Evil Cyborg, converted from their ASCII FBX files by `tools/fbx_ascii.py`
  and cut down to the joints the game poses. The game poses them itself from the same
  `PlayerPose` that drives every animation and emote. Gillian is the character designer's own
  model.
- **Guns and props** (`resources/models/`): Quaternius's Sci-Fi Essentials Kit (the rifles and
  ray pistols, grenades, mines, ammo, armor and health) and Drummyfish's Oldschool AFPS Weapons
  (the launchers and heavy guns). Each gun's light panels are recoloured to match what it fires.
- **Arenas** (`resources/kit/`): Quaternius's Modular Sci-Fi MegaKit. The importer packs the
  pieces the game uses into `pieces.bin` with their trim-sheet textures and glow maps; when a
  level loads, `src/render/level_dressing.cpp` covers every box with them: floor tiles on the
  world's 4 m grid, wall panels stacked to each wall's height, columns on slim pillars and
  crates on small blocks. The boxes stay what players collide with; each arena picks its own
  pieces and keeps its box colours as a tint.
- **Skies** (`resources/sky/`): vladislavzh's Retro Skyboxes, one per arena, packed as a
  3 x 2 atlas.

Everything is drawn with one fragment shader (`resources/shaders/arena.fs`). When a level loads,
its dressed triangles are split until no edge is longer than 1.5 m and each vertex gets baked
ambient occlusion, soft sun shadows and the light of the level's colored lamps (with shadows),
cached per half metre; this takes a few tenths of a second. On top of that the shader adds sun and sky light,
specular highlights, up to 12 point lights per frame (muzzle flashes, explosions, rail
beams, orbs, nearby lamps), height fog and ACES tone mapping. Each arena's lighting is an
`ArenaTheme` in `src/game/arena.cpp` / `arena_levels.cpp`; its sky is found by its name.

Edges are anti-aliased with the engine's anti-aliasing: 4x MSAA natively (clamped to what the
GPU supports) and FXAA in the browser. The engine's `-msaa <samples>` and `-fxaa` command line
options override that, e.g. `./build-linux/Release/evo-tournament -msaa 8 -fxaa`.

## UI

The menus and the HUD use the engine's RmlUi backend. `resources/ui/evo.rml` and `evo.rcss`
describe them; the game fills in a data model every frame and the form controls (name, sliders,
room code) write straight back into it. The UI scales down on small windows such as phones.

## Layout

```
src/game/    match rules, movement, bots, arenas (arena_levels.cpp), game scene; game_scene_ui.cpp fills the UI
src/ui/      the RmlUi data model behind the menus and the HUD
src/net/     transports (UDP, WebRTC bridge) and the host/client session
src/render/  level dressing (kit pieces) and light baking, renderer wrapper, skinned characters and
             static models, particles, blood and gore
src/audio/   sound playback on the engine's miniaudio backend
web/         HTML shell and the PeerJS bridge (emscripten JS library)
resources/   shaders, characters, models, the level kit, skies (see CREDITS.md), synthesized sounds,
             font, UI documents (ui/evo.rml, evo.rcss), engine component templates
tools/       import_art.py (fetches and converts the art, with fbx_ascii.py),
             generate_sounds.py (the sound effects are synthesized by this script)
```

The art is CC0 from OpenGameArt.org (see `resources/CREDITS.md`); the sound effects are
synthesized for this project. The UI font is DejaVu Sans (see `resources/fonts/LICENSE-DejaVu.txt`).
