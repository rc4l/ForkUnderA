# Performance

Read this before making something faster, and before adding a cache, an index, a pool or parallel work. How to run the tools is in
the `perf-telemetry` skill; this page is about which change to make and how to know it worked.

- [Find the cause first](#find-the-cause-first)
- [Choose the smallest cure](#choose-the-smallest-cure)
- [Caches](#caches)
- [Change logs](#change-logs)
- [Parallel work](#parallel-work)
- [Measure it](#measure-it)
- [Prove it is the same](#prove-it-is-the-same)
- [Keep it or drop it](#keep-it-or-drop-it)

## Find the cause first

Count before you theorise. How many items were visited, how many mattered, how many had changed since last time? A walk that
visits thousands to find three names its own cure. Theories formed without the count have mostly been wrong here, and
convincing.

Ask what kind of slow it is:

- **Too much work:** the count is high. Do less of it.
- **Memory:** the count is fair but each visit waits for a cold object. Fewer instructions will not help, and neither will a
  cache whose key sits in that same cold object.
- **Waiting:** a lock, a sleeping worker, a full queue. The work itself may be fine.
- **Once in a while:** the average is good and the worst case is not. Something loads, compiles or grows on first use.

## Choose the smallest cure

In order of preference. The early ones remove work and add little to keep correct. The later ones add state that can go wrong.

1. **Do not do it.** Nothing reads the result, the item cannot be reached or seen, or the answer is known from what was already
   tested. Question the request too: "every step needs this" often means "the few steps where it could change the outcome".
2. **Test the cheap thing first.** Order the tests by cost and by how many candidates each removes.
3. **Do it once.** Move it out of the inner loop, to once a step, or to load time.
4. **Walk only those concerned.** Keep a list or an index by the thing you look up.
5. **Handle only what changed.** See [change logs](#change-logs).
6. **Remember the answer.** See [caches](#caches).
7. **Change in place** instead of building again, or let the GPU derive it from a small input.
8. **Lay the data out for the walk:** a compact array of just what the first test reads.
9. **Reuse the memory** with a pool or a buffer that keeps its room.
10. **Split it over workers.** See [parallel work](#parallel-work).

Work moved to another thread is not work saved. It costs a core that something else wanted, and often a step of delay. Remove
what can be removed first, and do not trade latency for throughput without asking the user.

An index or a compact array must give items **in the order the old walk did**. Which item comes first decides who is hit, which
sound is kept and which random number is drawn, so a change of order is a change of behaviour.

## Caches

A cache is a claim that nothing it depends on has changed. Write the claim down:

```cpp
struct Key
{
	uint32_t id;          // which item, never its address alone: addresses are used again
	uint32_t generation;  // moves when the slot is given to another item
	uint32_t version;     // moves on every change to what the answer reads
	uint32_t settings;    // options that change the answer
};
```

- **Everything the decision reads is in the key**, or moves something that is. When the decision gains an input, the key gains
  it in the same change.
- **Say what empties it**, and hook each: the item removed, the level replaced, the same level loaded again, a setting changed,
  the device lost, exit. An equal count or an equal pointer does not mean it is the same map.
- **Check a hit against the source where that is cheap**, such as the found object's own name.
- **Compare before you clear.** Clear first and everything looks changed.
- **Compare with what the reader holds now**, not with what it was first given.
- **On disk**, the key includes the format, the compiler or library version and the build options, and a damaged file is a miss.
- **Do not remember failures** unless you know what would turn them into successes.
- **Give a full cache a defined behaviour**, and count it. One that quietly stops helping is found months later.

## Change logs

To avoid scanning everything for differences, have the writers note what they change:

```cpp
void SetValue(Item &item, int value)
{
	if (item.value == value)
		return;
	item.value = value;
	NoteChanged(item);   // once an item: a flag on it says it is listed already
}

for (int id : changed)
	Take(items[id]);
```

This is quick and fragile, since one writer that skips the setter leaves a stale answer with no error. So:

- Search for direct writes to the field, not only for calls to the setter.
- Compare a small rotating slice in full each step. A miss then mends itself soon, and a counter shows it. The counter should
  read zero.
- Compare everything after a load or a reset, which write without setters.
- If anything might have written behind the log's back, fall back to the whole scan. The slow way must always be available and
  always right.

## Parallel work

Use it when the work is real, the same shape per item, and needed within the same frame.

- Chunks gather into parts of their own, and the parts are joined in order. Never append to a shared list as workers finish.
- Give each worker scratch of its own, padded apart. A shared counter in the inner loop can cost more than the work.
- Read on the workers, and create or change engine objects on the owning thread afterwards, in order.
- Test it with one worker, with none, and with more than there are items.
- A worker that loses its core holds up everyone who waits for it. Measure on a busy machine too, and do not have idle workers
  spin.

## Measure it

- **Use real content that does the thing.** Read back the map, the settings and the number of items first. A fight is measured by
  fighting: a walk past idle items says nothing about them. Try a heavy case and an ordinary one.
- **Compare inside one session**, turns about, at least three rounds, best with one build and a switch. Different days, builds
  with different optimisation settings differ by more than most improvements.
- **Know the noise.** Measure the same thing twice before you compare two things. A difference inside that is no difference.
- **Look at the change's own region**, per unit of work, as well as the whole frame.
- **Report the worst case** (p99, frames over budget) with the median. Players feel the worst case.
- **Distrust a huge win.** It is often work that no longer happens and should. Look at the picture, and count the items.
- **Watch the instruments.** Counters in an inner loop and growing trace buffers have caused the very stalls being hunted. Remove
  those added for one investigation.
- **Measure the unused case**, which is what most players run.

## Prove it is the same

A faster answer has to be the same answer. Pick at least one:

- **Old against new:** keep the old way as the oracle in a test, over random and extreme inputs.
- **A check mode:** a dev-only setting that computes both ways while the game runs, uses the old one and counts disagreements.
  Run it over real play and report how many answers it compared.
- **A recorded run:** the state after every step matches. Run the old build twice first, to know what differs by itself.
- **Pictures** against the old build or the reference, with the scene's own noise known.

If it is not exact, say so: what differs, how much, for how long, and who would notice. A change to how the game plays goes behind
a setting whose off value is the old behaviour, and the user decides the default.

Keep a switch back to the old path while a risky change is young. Remove it, and the old path, once nobody needs to compare.

## Keep it or drop it

- Keep a small exact gain when it is contained. Drop one inside the noise, however elegant.
- Drop a gain that needs every future writer to remember something, unless it is large and a check enforces it.
- Before a large change, build the crudest version that shows the most it could gain. Stop there if that is not enough.
- Write down what was tried and why it was dropped, in the README or the pull request, with the number. Otherwise it will be
  tried again.
- A result belongs with its content, build, machine and date. Do not quote it for anything else.
