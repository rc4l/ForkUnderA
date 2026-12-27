---
name: architecture
description: The design pattern engine code in this repo follows, so that new work stays testable and fast - pure decisions with thin glue, one owner per fact, dependencies that point down, data placed by who reads it, copies between threads, and caches that know when they are wrong. Use before designing or writing any feature, refactor, optimization, cache, index, pool, queue or threaded work in the engine's C++, when deciding where a piece of code or a field belongs, and when reviewing a change for structure or speed, even if the request only says "add", "fix" or "make it faster".
---

# Architecture

Code here runs inside an old, large engine, in a loop that has a few milliseconds a step and thousands of things to
visit in each. Two goals pull on every change: a person or a session with no history must be able to understand and test it,
and it must not cost time when it has nothing to do. The pattern below serves both, because a rule that is small, pure and
told exactly what changed is also the one that is cheap to run and easy to prove.

The examples are deliberately abstract: an *item* is any of the many things a step visits, a *step* is one pass of the
simulation, a *reader* is whatever uses the result. Before you write, find the nearest existing feature doing the same kind of job
and follow its shape: search `src/zandronum/src/features/*/README.md` for the engine function you are about to hook, since each
README lists its hooks.

| Read | When |
|---|---|
| [references/performance.md](references/performance.md) | the change is meant to be faster, runs per item or per frame, or adds a cache, index, pool or parallel work |
| [references/pitfalls.md](references/pitfalls.md) | before calling a design final, and when reviewing: how changes like this have failed |

## Answer these before writing

Many faults here came from a question nobody asked, not from code that was hard to write. Answer with a search, not from
memory, and keep the answers for the feature's README.

1. **Who owns the fact?** Name the one place that decides it. If the answer is already worked out somewhere, call that.
2. **What does the decision read?** Those values are the pure function's arguments, and later the key of any cache.
3. **Who else writes those values, and who reads the result?** List every one, including code that writes a field without its
   setter, scripts, loads, and network messages. If the list is long, look for a design that needs none of them told, such as each
   item reporting itself as it is visited.
4. **When does it run?** On which thread, how many times a step, and what ran before and after it that depends on the order. If an
   answer may be a step old, decide that on purpose and write it down.
5. **What does it cost when unused?** Aim for one cheap test, or nothing at all.
6. **What ends it?** Removal of the item, a new level, the same level loaded again, a restart, a disconnect, a saved game
   made before it existed.
7. **What does each machine do?** The server decides. Say what is sent, what a client works out itself, and what someone
   who joins late gets. A client may work out what only its player sees, or predict what the server then confirms, but no more.

## The shape of a feature

Three layers, each knowing less about the engine than the one above it:

| Layer | Holds | Knows the engine? |
|---|---|---|
| **Hook** | one or two lines in an old file: "ask the feature", "tell the feature" | it is the engine |
| **Glue** | gathers values, calls the decision, applies the answer, owns the feature's state | yes |
| **Decision** | the rule or the arithmetic, `Compute*` in `computation/<name>_compute.*` | no engine header at all |

```cpp
// Decision: plain values in, plain answer out, so a test needs no engine.
struct Request { int64_t distance; int64_t reach; bool blocked; };
enum class Answer { Skip, Wait, Act };
Answer ComputeAnswer(const Request &r);

// Glue: gathers and applies; the rule itself is above.
void Consider(Item *item)
{
	const Request r = { DistanceTo(item), item->reach, IsBlocked(item) };
	if (ComputeAnswer(r) == Answer::Act)
		Apply(item);
}

// Hook, in the old file:
	feature::Consider(item);
```

- **Put the whole decision below the line**, not just its arithmetic: which candidate wins, what order, when to give up, what
  counts as changed. A function that returns a list of what to do is still pure.
- **Give outcomes names.** "Nothing to do", "not ready", "refused" and "failed" lead to different actions, so one `false` or
  `-1` for two of them will be misread by the next caller.
- **Let hot helpers be inline in their header.** Purity costs nothing when the compiler can see through the call.
- **Glue may guard, not judge.** Whether the feature is on, the item exists, this machine is the server or the data is ready can be a
  plain early return, and so can a cheap test that saves gathering expensive inputs. Which outcome the game gets is the decision's.
- **Hooks stay small and are listed** in the README with the file and function. That list is how the next person finds out
  what a change to the old code can break.
- **Leave the old path's behaviour exactly alone** when the feature is off or not asked for: the same calls in the same order,
  the same random draws.

`src/zandronum/src/features/README.md` has the folder and build rules, `writing-tests` the test layout, `fua-naming` the names.

## One owner per fact

When a second place needs an answer, move the first one's body into something both call. Do it at the second caller: copies
agree on the day they are written and drift on the first fix.

- One reader for one format, one accessor for one relation, one predicate for one question. Two sides of a message, or a save
  and its load, use one description of the record.
- A list that must match another list is generated from it, or a test or a `static_assert` compares them.
- Prefer a table with one loop over a branch added per case.
- Something counted in two places will be counted twice. Say which one counts.

## Dependencies point down

A low feature never includes a high one, and nothing outside a feature reaches below its folder's root except into
`computation/`. When the low one must cause something above it, the high one installs a function at startup:

```cpp
// Low feature: owns the moment, not the consequence.
using Listener = void (*)(int item);
void SetListener(Listener listener);

// High feature, at startup:
low::SetListener([](int item) { MarkForRebuild(item); });
```

If two features need each other, the shared part belongs in a third below both. `tools/layering_tripwire.py` finds cycles and
deep includes. `tools/boundary_tripwire.py` finds a read or write across a guarded line; its counts of old exceptions may only
shrink, so route the new code properly rather than raising one.

## Place data by who touches it

- **The same for a whole kind:** keep it once on the kind. A value per item has to earn its place.
- **Read every step for most items:** keep it together, in the hot part of the item, or in a compact array beside it.
- **Rare:** in a side block or a pool made on first write, found by a small index, with a shared default for those without.
- **Belongs to one map or one device:** give it that lifetime, and do not let a longer-lived object hold it.

Measure what is hot on real content before moving a field. Tracing the engine's own reads misses scripts and mods, and a field
that looked cold has been the busiest one in somebody's mod.

## Crossing threads

The simulation writes the live state. Everything drawn comes from a copy, filled at one handoff between steps. What a step
wants done outside itself goes in a queue that the handoff empties in order. `game-thread` has the rules and the checks.

- Queue values, never a pointer to something that may be gone or was on the stack.
- A question must not act. No lazy load, first-use initialisation or bookkeeping inside a getter that a worker can reach.
- Workers read only what was published before they started. What they lack goes back to the owning thread.
- Work split over workers gives the same result as one thread would: each writes only its own part, and the parts are joined in
  order.
- Before you move a step, list what ran after it and counted on it.

## Randomness and time

- Cosmetic code and optional features draw from a random stream of their own, so turning one on never changes the game.
- Budget the simulation's work in counted units, not milliseconds, or two machines disagree.

## Prove it

| Claim | Evidence |
|---|---|
| The rule is right | unit tests of the pure part at 100%, every branch, the limits of each type included |
| The fault is fixed | a test or scenario that **fails on the build before the change** and passes after |
| It matches the reference | the same input run in both, with intended differences written down |
| Nothing else changed | an old-against-new comparison on real content, and the tests of every caller found in question 3 |
| It is faster | a measurement, as [references/performance.md](references/performance.md) describes |
| It works online | server, client, late joiner, with lag and loss (`netcode-adaptation`, `netplay-testing`) |

A check that has never failed proves nothing, so break the change once and see the check notice.

A hazard found once becomes a machine check where one is possible, since a comment asking people to be careful does not
survive the next change.

## Before calling it done

- [ ] Every rule is in a pure helper with a test, and the glue only guards, gathers and applies.
- [ ] No answer is worked out in two places.
- [ ] Every writer of every cached or copied value is accounted for, and so is each end of its life from question 6.
- [ ] Unused, it costs one test or less, and the old behaviour is unchanged.
- [ ] Everything it builds on is on by default, or the README and the pull request name the setting it needs.
- [ ] The README says what it does and why, lists the hooks, names the tests, and says what is not exact.
- [ ] Failed experiments, counters added for one investigation and abandoned paths are gone from the diff.
- [ ] `python3 tools/layering_tripwire.py`, `python3 tools/boundary_tripwire.py` and the coverage gate pass.
- [ ] The pull request says what was run, on what, and what was not.
