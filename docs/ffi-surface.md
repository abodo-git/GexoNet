# The FFI surface: six functions, and what they do with wrong input

The plan's M11 asks for every entry point validated, no shell or path injection,
and no unvalidated input reaching a firewall call. This is that review, written
from the code rather than from the intent. It covers what was checked, what the
check found, and what is still unchecked.

## What Dart can call

Six functions are exported from the core (`core/src/api/api.cpp`, the
`extern "C"` block). Nothing else in the library has external linkage.

| Export | Takes | Wrong input |
| --- | --- | --- |
| `gexonet_abi_version` | nothing | n/a |
| `gexonet_start` | a config object, a callback, a context, an error out | `config_json` is ignored today: the parameter is read as `(void)` at the top of the function. There is nothing to validate because nothing reads it, and the day it carries settings it needs a real parser before it carries anything that matters. A null callback is refused by the runtime rather than dereferenced. |
| `gexonet_stop` | nothing | n/a |
| `gexonet_request` | a method name, a flat parameter object | A null method returns a null pointer, not a crash. An unknown method falls through the fixed `if` chain and comes back as a JSON error. A null parameter object is tolerated by every handler, because both field readers return their fallback when the string is null. |
| `gexonet_query` | the same | Same shape as the request path. |
| `gexonet_free_string` | a pointer the library returned | `std::free(nullptr)` is a no-op, so a null is harmless. A pointer the library did not return is the caller's mistake and nothing can catch it. |

## The spine: what a handler does with a value that is present but wrong

Both readers are finders, not parsers. `JsonInt` looks for `"key"`, then a
colon, then reads a decimal, and returns its fallback when the key is missing or
when the characters after the colon are not a number. `JsonStr` does the same
and insists the value starts with a quote. That is the whole of the boundary, so
the question that matters is not whether the reader is safe in general, it is
what each handler does with the value it gets.

- `limits.upsert` reads eight fields and then refuses the one that would do
  damage: a byte budget of zero or less returns "a limit needs a byte budget"
  instead of writing a row that would alert on every byte. That is a value
  present but wrong being refused, and it is the pattern the rest should follow.
- The same handler now range-checks every field it stores: `scope` 0 or 1,
  `period` 0 or 1, `warn_percent` 1 to 100, `on_reach` 0, 1 or 2, `anchor_day` 1
  to 31. Each refusal names the field and both bounds, and nothing is written.
  Refusing rather than clamping is deliberate: a clamped value is one the caller
  believes it set, and a budget that quietly became something nobody chose is the
  difference between a warning at 80 percent and one that never fires.
  `core/tests/test_abi.cpp` drives each field through the ABI and then checks
  the stored list is byte for byte what it was before the attempts.
- A per-program budget is refused when it names no program: `scope` 1 with an
  `app_id` of zero is a limit that could never fire, and the person who set it
  would believe they were covered. The reply names `app_id`, and the same
  request with a program id is stored.
- A finder matches the first occurrence of the key name anywhere in the string.
  A nested object carrying the same key name would win over the outer one. No
  request on this surface sends nested objects today, and the comment in the
  code says a real parser belongs there when they do.

## The firewall call cannot be steered from outside

This was the item worth proving, and it holds. `rules.set` takes an app id. The
path that reaches `netsh` is looked up from the app's own process records
(`api.cpp`, in the rules handler and in the limits path that blocks on reach),
never from the request. The path is then quoted into the `netsh` arguments
(`core/src/win/firewall.cpp`, `ApplyFirewallRule`). A recorded path is a real
file path, and a real path cannot contain a double quote, so there is no
argument injection through that door. The rule is also read back from the
firewall before the app reports it as applied, so a rule the firewall did not
take is never reported as taken.

## The one fix: a shell, removed

`EnsureParentDirectory` made the folder that holds the database. On the
non-Windows branch it built a `mkdir -p '<dir>'` string and ran it through
`std::system`. A single quote in the path ended the quoting and the rest of the
line was read as another command.

**Severity, stated precisely.** The shipped Windows binary never took that
branch: the same `#ifdef` sent it to `CreateDirectoryA`. The branch was compiled
and run only by the non-Windows stub that the Linux tests link against, so the
exposure was the test harness on a build machine, not a user's machine. It is
fixed anyway, and fixed for the rule rather than for the exposure: the plan's own
mitigation line says no shell execution, and a line that runs a constructed
string through a shell is a line waiting for the next person to compile it
somewhere new.

The fix moves the function to `core/src/common/file_paths.cpp`, built for every
host, and uses `std::filesystem::create_directories`. No process, no quoting, no
shell. `core/tests/test_file_paths.cpp` covers the ordinary nested path and a
path with a single quote in it, which would have created a differently named
folder before. The Windows behaviour is the same as before: every missing
component is created, and a failure is left to the open that follows, which
reports the real error.

## A refusal the caller discards is a silent failure

Range checks in the core only protect someone if the window shows the refusal.
`addLimit` sent the request and refreshed without reading the reply, so once the
checks landed a bad budget closed the dialog and said nothing, which is worse
than the old behaviour: before, the value was at least stored. The reply is now
read. On a refusal the dialog stays open, the core's own sentence is shown as it
comes, and what was typed stays in the fields so it can be corrected rather than
retyped. The window does not write its own version of the rule; it knows nothing
about the bounds and should not learn them twice.

`app/test/home_shell_test.dart` covers it: a fixture that refuses the budget, a
tapped Save, and three checks, that the sentence is on screen, that the dialog is
still there with the typed number in it, and that nothing was stored.

## Still unchecked

- Nothing else on this surface is unchecked. The two things found and fixed
  here were a stored value nobody chose (the four fields, then `scope`) and a
  per-program budget with no program.
- `config_json` on `gexonet_start` is reserved, not unfinished: the only caller
  (`app/lib/core/ffi_core.dart`) passes the literal `{}` and the core reads it as
  `(void)config_json`. It stays where it is, so the day a setting has to reach
  the core there is a place to put it. Deleting it would cost an ABI bump and
  buy nothing.
- The finder's first-match rule against nested objects, as above.
- `config_json` on `gexonet_start`, which nothing reads yet.
- The two `CreateProcessW` calls that start another copy of this program use the
  module's own path and a fixed argument, both bounded buffers. They were read
  and not changed.
