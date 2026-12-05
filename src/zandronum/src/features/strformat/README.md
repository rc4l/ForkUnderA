# features/strformat

FString's `%d` (`zstrformat.cpp`) made a negative number positive with `sintarg = -sintarg`, which overflows for
INT_MIN. GCC may then treat the result as positive and drop the one digit it divides out past INT_MAX, so on Linux
INT_MIN printed as `-./,),(-*,(` (ACS `Print`/`Log` of `FixedDiv(-1.0, 0)`, in the acsolder scenario). MSVC kept the
guard, so Windows printed `-2147483648`. The 64-bit path had the same negation.

- `computation/intmagnitude_compute`: `ComputeIntMagnitude` and `ComputeInt64Magnitude`, the magnitude negated in
  unsigned arithmetic.

UZDoom replaced this formatter with stb_sprintf (uzdoom@fdad3186a6c15180c04e10d2da8f9ad3e3e8b3df); the helper is the
smaller change and leaves every other number as it printed.

## Hooks

- `zstrformat.cpp` `StringFormat::VWorker`: the signed `%d`/`%i` and 64-bit paths take their magnitude from the helpers.
