# Several sounds on one channel (`CHAN_OVERLAP`)

Ports UZDoom's overlapping sound channels. Before this, each actor had 8 channels holding one sound
each: a new sound on a channel stopped the old one, and `CHAN_AUTO` took a free channel and was
dropped when all 8 were busy.

- **`CHAN_AUTO` overlaps** (`uzdoom@4881ec257a`): it plays on channel 0 beside the actor's other
  auto sounds, with no limit per actor. `A_StopSound(CHAN_AUTO)` stops them all.
- **`CHAN_OVERLAP` (8192)** (`uzdoom@e82565373f`): added to a channel, the sound plays beside what
  that slot already holds instead of replacing it. It is a channel flag, like `CHAN_LOOP`, so it works
  in `A_PlaySound`'s slot (`CHAN_BODY | CHAN_OVERLAP`) and ACS `PlaySound`'s channel. `A_StartSound`'s
  `CHANF_OVERLAP` sets it on the slot asked for, so `A_StopSound(slot)` still finds the sound.
- A sound without it replaces **every** sound on its slot, overlapped ones included.
  `A_StopSound`, `SoundVolume` and the playing checks (`A_StartSound`'s `CHANF_NOSTOP`, loops not
  restacked) act on all of them.
- `snd_channels` defaults to 128 and never goes under 8 (`uzdoom@005e6871f9`, `uzdoom@2a489e7753`),
  since overlapping sounds use more voices at once. A config that saved 32 keeps it; Sound options →
  Sound channels changes it, after a sound restart.
- `compat_soundslots` (`COMPATF_MAGICSILENCE`) still moves every sound to `CHAN_WEAPON` first, so
  `CHAN_AUTO` cuts there as before; an explicit `CHAN_OVERLAP` still overlaps, as in UZDoom.

## Flags, at UZDoom's values

| DECORATE | Value | What it does here |
|---|---|---|
| `CHAN_LOOP` / `CHANF_LOOP` | 256 | loops the sound (`CHAN_LOOP` in A_PlaySound's slot, as before; now named) |
| `CHAN_NOSTOP` / `CHANF_NOSTOP` | 4096 | starts nothing while the actor already plays this sound on the slot, as uzdoom's `S_PlaySoundPitch` checks; a different sound still starts |
| `CHAN_ANYSOUND` | 0x400000 | internal, with `CHAN_NOSTOP`: starts nothing while the slot plays any sound, for a monster's idle sound and Hexen's lightning |
| `CHAN_OVERLAP` / `CHANF_OVERLAP` | 8192 | plays beside what the slot holds |
| `CHAN_PICKUP` | `CHAN_ITEM\|CHAN_MAYBE_LOCAL` | as in UZDoom |
| `CHANF_LISTENERZ`, `CHANF_MAYBE_LOCAL`, `CHANF_UI`, `CHANF_NOPAUSE` | 8, 16, 32, 64 | now reach the sound from A_StartSound, which dropped them |
| `CHANF_LOOPING` | `CHANF_LOOP\|CHANF_NOSTOP` | uzdoom's stand-in for the old looping argument |
| `CHANF_LOCAL` | 16384 | (`uzdoom@b7e1a35e6f`) plays with no source at full volume for the player whose view the actor is, its loop and `CHANF_NOSTOP` weighed against the sounds with no source; also in ACS `PlaySound`'s channel |
| `CHANF_TRANSIENT` | `0x8000` | leaves the sound out of savegames, so a loaded game does not restart it (`ComputeChannelSaved`) |
| `CHANF_FORCE` | `0x10000` | starts a one-shot even while sound is paused (a menu, a time freeze), where it plays once sound resumes (`ComputePauseBlocksStart`) |
| `CHANF_SINGULAR` | `0x20000` | (`uzdoom@acfe82b9a8`) starts nothing while this sound already plays anywhere, as SNDINFO's `$singular` |
| `CHAN_SKINVOLUME` | 0x800000 | internal, for `A_PlayerScream`: a player's sound keeps the `$volume` of the sound `$playeralias` ties it to |
| `CHANF_RUMBLE`, `CHANF_NORUMBLE` | `0x40000`, `0x80000` | accepted and dropped: UZDoom's haptics hints, with no haptics here |

`CHAN_NOSTOP` lives in `S_Sound(actor)`, so A_PlaySound, A_StartSound and ACS `PlaySound` share it.
A server plays nothing and can't tell whether a sound still plays, so engine code that starts one only
over silence passes the flag instead of asking `S_IsActorPlayingSomething` first: idle sounds, howls,
`+RIPSOUNDNORESTART`, crush pain. Asked on a server, that function answers for the loops it told its
clients of alone.
Only clients hold the sounds, so online the server sends `SoundActorIfNotPlaying` and each client
decides.

A_PlaySound's and ACS `PlaySound`'s local loops add `CHAN_NOSTOP`, as UZDoom's do, so a local loop
started again does not restart. A `$singular` or `CHANF_SINGULAR` sound is held back by a copy that plays
or that a tic queued, never by an evicted one: two in one tic on the game thread once left the second's
evicted loop refusing the first its start at the handoff, and neither played.

Not ported: UZDoom's channel numbers past 7 (a slot is still masked to 0-7).

## Online

The flags ride in the channel of `Sound`, `SoundActor`, `SoundActorIfNotPlaying`, `SoundSector` and
`FuaSoundActorAt`, a variable-length field (a long only for `CHAN_SINGULAR`), and each client decides
`CHAN_NOSTOP` and `CHAN_SINGULAR` against the sounds it holds. `Sound` carries a start time too, for a local
sound started partway in. `SoundPoint` keeps its byte, so a snapshot client's positional sound of an
entity it has not yet believed in drops them.
The server keeps one record per looping sound rather than per channel, so a late joiner hears every
overlapping loop, and an overlapping one-shot sound no longer drops the slot's loop from that record.
Every server `S_Sound` on an actor reports its one-shot to the record (`ComputeOneShotReported`) and
every `S_StopSound` on an actor its stop, so a death or pain sound on a loop's slot drops the loop
there as it does on each client, and a joiner is never sent a loop the server has stopped. The
record notes the loop such a one-shot cut (`ZxLoopCut`), which features/net-snapshot's send asks.
A client whose near limit or `$singular` refuses an actor's one-shot still stops that actor's
loops on the slot (`ComputeRefusedStartCutsLoop`), as the record did; offline stays stock.

## In-engine hooks

- `s_sound.h`: `CHAN_NOSTOP`, `CHAN_OVERLAP`, `CHAN_LOCAL`, `CHAN_SINGULAR`; `CHAN_QUEUED` moved to `0x100000` to free 16384;
  `CHAN_TOLD` marks what a client started on the server's word (features/net-client, `ComputeStopEnds`).
- `s_sound.cpp`: `S_StartSound` (CHAN_AUTO's flags, stopping every sound on the slot, the near limit counting a tic's
  queued sounds through `ComputeCountsTowardLimit`), `S_Sound(actor)`
  (`CHAN_NOSTOP`), `S_Sound(channel)` (a local sound's `CHAN_NOSTOP` through `S_IsUnpositionedPlayingSomething`),
  `CHAN_SINGULAR` beside `$singular` in `S_StartSound`, `S_RestartSound` and `S_CheckSingular`,
  `S_IsActorPlayingSomething` and `S_ChangeSoundVolume` over every sound;
  `snd_channels`; `listsoundchannels` prints each sound's channel and flags.
- `thingdef/thingdef_codeptr.cpp`: `A_StartSound` builds its channel with `ComputeStartSoundChannel` and sends a
  `CHANF_LOCAL` sound through `features/net-replication`'s `PlayLocalSound`;
  `A_PlaySoundEx` records its one-shot sounds on the slot instead of the channel name's index.
- `cl_main.cpp`: `SoundActorIfNotPlaying` checks the slot alone; `Sound` plays at its start time.
- `p_acs.cpp`: `PlaySound`'s channel with `CHANF_LOCAL` plays locally.
- `sv_commands.cpp`, `protocolspec/spec.sounds.txt`, `spec.misc.txt`: the variable channel and `Sound`'s start time.
- `sv_main.cpp`: the looping-sound record (`SERVER_UpdateLoopingChannels` and friends), and the
  loop a one-shot cut this tic (`SERVER_LoopCutThisTic`).
- `s_sound.cpp`: the server's `S_Sound` and `S_StopSound` on an actor report to the record, and
  a client's `S_StartSound` stops the slot's loops for a refused one-shot.
- `wadsrc/static/actors/constants.txt`: the DECORATE flags above.

The pure parts are `computation/sound_overlap_compute`; `soundactor_wire_nettest.cpp` pins the
command's bytes with the flags and an amplified volume. The `sound-channels` skill runs every rule in a
live engine, single player and with a late joiner.
