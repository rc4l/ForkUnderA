# Pitfalls

How changes of this kind have gone wrong here, several of them more than once. Each has the question that would have found it. In a
review, go through the groups that the diff touches.

## Something changed and nobody was told

| What happened | Ask |
|---|---|
| A cache keyed by address served a new object that was given a dead one's address | What tells this cache that its object is gone? |
| The decision gained an input and the key did not | Is every value the function reads in the key? |
| One writer set the field directly, past the setter | Did I search for writes to the field itself? |
| A baseline was refreshed when the *count* changed, so loading the same map again kept the old one | Does it work when the same thing is loaded twice in a row? |
| A baseline was taken before setup had finished | What still writes after this point? |
| Work was prepared ahead, then a message changed what it was based on | What voids prepared work, and does every writer count? |

## Something was gone, or not there yet

| What happened | Ask |
|---|---|
| Queued work held a pointer to a local or to a removed item | Does the queue hold values, or something looked up again when used? |
| Acting on one entry of a list removed another | Is each entry read again just before its turn? |
| Static or per-thread data was freed before the last code to use it | Who still runs during exit, a restart and a device loss? |
| A plain memory copy duplicated an owning pointer | Is anything in this struct owned? |
| A getter loaded something on first use, from two workers at once | Can this read cause a write? |
| A base constructor asked for the final type and got the base | What runs while the object is half made? |
| "Not ready" and "nothing" had the same value, so things vanished | Does each outcome have a value of its own? |

## The order was holding it up

| What happened | Ask |
|---|---|
| A step was moved, and what ran after it now saw old state | What ran between the old place and the new one? |
| An item found itself in a list it had just joined, and counted itself as another | Is it registered before or after the check? |
| A limit ignored what was queued but not yet done | Does the count include what is on its way? |
| A tie went to whichever came last, which varied | Is there a rule for ties that does not depend on order? |
| Code that catches up made itself later by catching up | When it does not help, what makes it stop? |

## There were two of something

| What happened | Ask |
|---|---|
| A second copy of each item was added, and searches, traces and counts found both | Which readers walk these, and which copy should each one see? |
| Two readers of one format, and only one was changed | Who else reads this layout: saves, messages, tools, mods? |
| Totals were counted by the server and by each client | Who counts? |
| Data was moved, and code reaching it by another route was missed | What reads it by offset, by name or through a default object? |

## Numbers

- The smallest negative value has no positive twin, so negating it, or taking its absolute value, does nothing.
- Converting a negative float to an unsigned type gives different results on different processors. Go through a signed type.
- Widening a type leaves behind narrow temporaries, mixed-sign comparisons, and variable arguments read at the wrong size.
- A byte comparison of records also compares the padding. Clear the whole record first.
- Small rounding errors repeated every step become drift. Work from the start value, or carry the remainder.
- Input from maps, mods and messages is checked for range and refused with a message, never wrapped.
- Recursion over map data runs out of stack on somebody's map. Use an explicit list.

## Limits

A fixed limit that drops things in silence looks like a random fault. Take the limit from the device or the data, and when one is
needed, count what it turned away and say so once. When a table fills up, the feature should do less, not switch itself off.

## The first fix was too narrow

A fix often covers the shape in the report and misses its siblings. Before finishing, try the same fault with an item that:

- has nothing after it, or has already ended
- got the behaviour from a parent rather than its own definition
- was removed, and its place given to another
- was restored from a save, or seen first by a late joiner
- is refused, rather than accepted
- is one of thousands

Then search for the same mistake elsewhere, and fix the shared cause rather than each place it shows.

## It works on this machine

- Each file includes the standard headers for the names it uses. One compiler forgives what another refuses.
- Mixed types in a `?:`, and names that exist only in a development build, compile here and fail in another configuration. Build
  the variants: public and development, client and server alone.
- Tests that share a file name, a port or a fixed wait pass alone and fail together. Wait for the event, and give each run its
  own folder.
- A flaky test has a cause. Find it before raising a timeout, since it may be the fault the test is there to find.
- Read the whole result, including the count of tests that ran. A shortened summary has hidden a failure.
