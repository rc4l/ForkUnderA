# Builds the sound-channel test pk3: one tone lump per sound (sounds sharing a lump alias to one name and one $limit), and one emitter actor per channel rule.
# usage: py -I make_pk3.py OUT.pk3 [--numeric]   (--numeric writes the flags as numbers, for a binary that predates their DECORATE names)
import io, math, sys, wave, zipfile

SR = 11025
# The DECORATE flag names the emitters use, at uzdoom's values.
FLAGS = {'CHAN_OVERLAP': 8192, 'CHAN_NOSTOP': 4096, 'CHAN_LOOP': 256, 'CHAN_PICKUP': 19,
         'CHANF_OVERLAP': 8192, 'CHANF_NOSTOP': 4096, 'CHANF_LOOP': 256, 'CHANF_UI': 32, 'CHANF_LOOPING': 4352,
         'CHANF_LOCAL': 16384, 'CHANF_SINGULAR': 131072, 'CHANF_TRANSIENT': 32768, 'CHANF_FORCE': 65536}


def tone(freq, seconds=1):
    b = io.BytesIO()
    with wave.open(b, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(1); w.setframerate(SR)
        w.writeframes(bytes(128 + int(60 * math.sin(2 * math.pi * freq * i / SR)) for i in range(SR * seconds)))
    return b.getvalue()


def play(s, chan, loop=True):
    return f'A_PlaySound("fua/{s}", {chan}, 1, {"true" if loop else "false"})'


def start(s, flags):
    return f'A_StartSound("fua/{s}", CHAN_BODY, {flags})'


# The sounds SNDINFO marks $singular.
SINGULAR = {'ovg1', 'ovg2'}
# Sounds ten seconds long, so a start time and the sample a sound is at can be told apart from a 1 s tone's wrap.
LONG = {'ovla1', 'ovla2', 'ovla3'}


def start_at(s, slot, flags, seconds):
    return f'A_StartSound("fua/{s}", {slot}, {flags}, 1, ATTN_NORM, 0, {seconds})'


def start_on(s, slot, flags, atten='ATTN_NORM'):
    return f'A_StartSound("fua/{s}", {slot}, {flags}, 1, {atten})'

# Pickups check.mjs gives the player, whose actions run on the player.
ITEMS = {
    # A CHANF_LOCAL loop only that player hears, and an ATTN_NONE loop everyone does.
    'FuaOvLocalItem': [start_on('ovlo1', 'CHAN_BODY', 'CHANF_LOCAL|CHANF_LOOP'), start_on('ovlo2', 'CHAN_WEAPON', 'CHANF_LOOP', 'ATTN_NONE')],
    # Given during a time freeze, which pauses sound: the CHANF_FORCE one-shot starts and the plain one does not.
    'FuaOvForceItem': [start_on('ovf1', 'CHAN_BODY', 'CHANF_FORCE'), start_on('ovf2', 'CHAN_WEAPON', '0')],
}

# Each emitter's calls, all in one tic after it spawns.
CASES = {
    'FuaOvAuto': [play(f'ova{i}', 'CHAN_AUTO') for i in range(1, 11)],
    'FuaOvReplace': [play('ovr1', 'CHAN_BODY'), play('ovr2', 'CHAN_BODY')],
    'FuaOvOverlap': [play('ovo1', 'CHAN_BODY|CHAN_OVERLAP'), play('ovo2', 'CHAN_BODY|CHAN_OVERLAP')],
    'FuaOvReplaceAll': [play('ovp1', 'CHAN_BODY|CHAN_OVERLAP'), play('ovp2', 'CHAN_BODY|CHAN_OVERLAP'), play('ovp3', 'CHAN_BODY')],
    'FuaOvNoRestack': [start('ovn1', 'CHANF_OVERLAP|CHANF_LOOP'), start('ovn1', 'CHANF_OVERLAP|CHANF_LOOP')],
    'FuaOvOneShot': [play('ovq1', 'CHAN_BODY'), play('ovq2', 'CHAN_BODY|CHAN_OVERLAP', loop=False)],
    'FuaOvCut': [play('ovc1', 'CHAN_BODY'), play('ovc2', 'CHAN_BODY', loop=False)],
    'FuaOvNoStop': [play('ovx1', 'CHAN_BODY'), play('ovx1', 'CHAN_BODY|CHAN_NOSTOP', loop=False)],
    'FuaOvNoStopOther': [start('ovy1', 'CHANF_LOOP'), start('ovy2', 'CHANF_NOSTOP|CHANF_OVERLAP|CHANF_LOOP')],
    'FuaOvLoopFlag': [play('ovl1', 'CHAN_BODY|CHAN_LOOP', loop=False)],
    'FuaOvPickup': [play('ovk1', 'CHAN_PICKUP')],
    'FuaOvLooping': [start('ovm1', 'CHANF_LOOPING'), start('ovm1', 'CHANF_LOOPING')],
    'FuaOvUI': [start('ovu1', 'CHANF_UI|CHANF_LOOP')],
    # A $singular loop (SINGULAR above), which a tic on the game thread once restarted against its own channel and never played.
    'FuaOvSingular': [play('ovg1', 'CHAN_BODY')],
    # The same loop on four slots of one actor in one tic, which SNDINFO's default near limit (2 within 256 units) holds to two.
    'FuaOvNearLimit': [play('ovh1', 'CHAN_BODY'), play('ovh1', 'CHAN_WEAPON'), play('ovh1', 'CHAN_VOICE'), play('ovh1', 'CHAN_ITEM')],
    # Checked on its own (check.mjs --only FuaOvStart): it stops its slot 3 seconds after spawning.
    'FuaOvStart': [start('ovs1', 'CHANF_OVERLAP|CHANF_LOOP'), start('ovs2', 'CHANF_OVERLAP|CHANF_LOOP')],
    # A_StopSounds with its ends swapped stops slots 1 and 2 and leaves slot 5.
    'FuaOvStopSounds': [play('ovt1', 'CHAN_WEAPON'), play('ovt2', 'CHAN_VOICE'), play('ovt3', '5'), 'A_StopSounds(2, 1)'],
    # A_StopAllSounds stops every slot, CHAN_AUTO's overlapping loop among them.
    'FuaOvStopAll': [play('ovz1', 'CHAN_AUTO'), play('ovz2', 'CHAN_BODY'), 'A_StopAllSounds'],
    # A_SoundVolume turns one slot's loop down and holds another's at 1.
    'FuaOvVolume': [play('ovv1', 'CHAN_BODY'), play('ovv2', 'CHAN_WEAPON'), 'A_SoundVolume(CHAN_BODY, 0.25)', 'A_SoundVolume(CHAN_WEAPON, 3.0)'],
    # A_StartSoundIfNotSame skips a sound checked against itself and starts one checked against another.
    'FuaOvIfNotSame': ['A_StartSoundIfNotSame("fua/ovw1", "fua/ovw1", CHAN_BODY, CHANF_LOOP)', 'A_StartSoundIfNotSame("fua/ovw2", "fua/ovw1", CHAN_WEAPON, CHANF_LOOP)'],
    # A_SoundPitch raises one slot's loop an octave and leaves another slot's alone.
    'FuaOvPitch': [play('ovpa1', 'CHAN_BODY'), play('ovpa2', 'CHAN_WEAPON'), 'A_SoundPitch(CHAN_BODY, 2.0)'],
    # A_PlaySound's pitch plays a loop an octave down, and its local loop is heard by no one, since no player views from the emitter.
    'FuaOvPlayPitch': ['A_PlaySound("fua/ovpb1", CHAN_BODY, 1, true, ATTN_NORM, false, 0.5)', 'A_PlaySound("fua/ovpb2", CHAN_WEAPON, 1, true, ATTN_NORM, true)'],
    # A_StartSound's startTime: a loop 5 s in, a one-shot 4 s in, and one past its end, which never plays.
    'FuaOvStartAt': [start_at('ovla1', 'CHAN_BODY', 'CHANF_LOOP', 5.0), start_at('ovla2', 'CHAN_WEAPON', 0, 4.0), start_at('ovla3', 'CHAN_VOICE', 0, 20.0)],
    # CHANF_SINGULAR on two slots starts the loop once.
    'FuaOvSingularFlag': [start_on('ovsf1', 'CHAN_BODY', 'CHANF_SINGULAR|CHANF_LOOP'), start_on('ovsf1', 'CHAN_WEAPON', 'CHANF_SINGULAR|CHANF_LOOP')],
    # A $singular loop on two slots in one tic plays once; on the game thread the second's evicted copy once refused the first its start.
    'FuaOvSingularTwice': [play('ovg2', 'CHAN_BODY'), play('ovg2', 'CHAN_WEAPON')],
    # A CHANF_LOCAL loop on an emitter, which no player views from.
    'FuaOvLocal': [start_on('ovlo3', 'CHAN_BODY', 'CHANF_LOCAL|CHANF_LOOP')],
    # Checked after a save and load too: the CHANF_TRANSIENT loop is left out of the save and the plain one comes back.
    'FuaOvTransient': [start_on('ovtr1', 'CHAN_BODY', 'CHANF_TRANSIENT|CHANF_LOOP'), start_on('ovtr2', 'CHAN_WEAPON', 'CHANF_LOOP')],
}


def main():
    out, numeric = sys.argv[1], '--numeric' in sys.argv[2:]
    # --cases A,B builds only those emitters, so a binary older than a later emitter's functions still parses the pk3.
    wanted = sys.argv[sys.argv.index('--cases') + 1].split(',') if '--cases' in sys.argv else list(CASES) + list(ITEMS)
    cases = {n: c for n, c in CASES.items() if n in wanted}
    items = {n: c for n, c in ITEMS.items() if n in wanted}
    sounds = sorted({s.split('"')[0] for calls in list(cases.values()) + list(items.values()) for c in calls for s in c.split('"fua/')[1:]})
    lump = {s: 'FUAOV%03d' % i for i, s in enumerate(sounds)}
    decorate = ''
    for name, calls in cases.items():
        body = '\n'.join(f'\t\tTNT1 A 0 {c}' for c in calls)
        tail = '\t\tTNT1 A 105\n\t\tTNT1 A -1 A_StopSound(CHAN_BODY)\n' if name == 'FuaOvStart' else '\t\tTNT1 A -1\n'
        decorate += (f'actor {name}\n{{\n\t+NOINTERACTION\n\t+NOBLOCKMAP\n\t+NOGRAVITY\n\tRenderStyle None\n\tStates\n\t{{\n'
                     f'\tSpawn:\n\t\tTNT1 A 1\n{body}\n{tail}\t\tStop\n\t}}\n}}\n')
    for name, calls in items.items():
        body = '\n'.join(f'\t\tTNT1 A 0 {c}' for c in calls)
        decorate += f'actor {name} : CustomInventory\n{{\n\tStates\n\t{{\n\tSpawn:\n\t\tTNT1 A -1\n\t\tStop\n\tPickup:\n{body}\n\t\tStop\n\t}}\n}}\n'
    if numeric:
        for flag in sorted(FLAGS, key=len, reverse=True):
            decorate = decorate.replace(flag, str(FLAGS[flag]))
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
        for i, s in enumerate(sounds):
            z.writestr(f'sounds/{lump[s]}.wav', tone(300 + 23 * i, 10 if s in LONG else 1))
        z.writestr('SNDINFO', ''.join(f'fua/{s} {lump[s]}\n' for s in sounds) + ''.join(f'$singular fua/{s}\n' for s in sorted(SINGULAR)))
        z.writestr('DECORATE', decorate)
    print(f'{out}: {len(sounds)} sounds, {len(cases)} emitters, {len(items)} pickups{" (numeric flags)" if numeric else ""}')


main()
