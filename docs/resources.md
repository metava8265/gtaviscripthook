# Resources

Resources are written in C, C++, C# or Blood and compiled to WebAssembly *(`.wasm`)*.

They go in `resources/`.

See [ext/examples/resources](../ext/examples/resources) for one example per language.

### How resources run

1. On the first frame, every resource loads in load order and its start runs.
2. Every frame, every resource ticks.
3. Natives run on a game script thread of their own.

### Resource folder

```
resources/
  example/
    resource.ini
    main.wasm
```

`resource.ini` names the module to load:

```ini
[resource]
entry = main.wasm
```

A resource may use 64 MB of memory. Ask for more with `memory`, in MB, up to 4096:

```ini
[resource]
entry = main.wasm
memory = 256
```

Each call into a resource has a fuel limit, about one fuel per WebAssembly instruction:

- 1,000,000,000 to load and start.
- 100,000,000 for each tick, event, export and stop.

A resource that runs out of fuel, or runs for more than 0.5 s, stops until it is restarted.

`trusted = true` lets a resource call any native with any arguments, unchecked.

Two natives are held back:

| Native | Who can call it | Why |
| --- | --- | --- |
| `_UNNAMED::_0X86791FDDB8F1D6FA` | No resource | The game writes to its buffer after the call |
| `_UNNAMED::_0X57CD9BE02CC675FC` | Trusted only | It runs a game script function |

Only trust a resource you wrote or read.

`depends` names the resources this one needs, with commas between them:

```ini
[resource]
entry = main.wasm
depends = core, menu
```

- They start first.
- A resource waits while one it needs is missing, disabled or stopped, and starts once it runs.
- Restarting a resource also restarts the resources that depend on it.
- A resource that depends on itself, through others or not, does not start.

Other keys are metadata, such as `version` or `author`.

An empty resource name reads the metadata of the resource asking.

### Building

```powershell
./tools/build.ps1 resources/example
```

This compiles every source file in the folder, subfolders too, into the `entry` of its `resource.ini`.

- A resource is written in one of C and C++, C# or Blood.
- C and C++ files can be mixed, and each one compiles on its own, then they link.
- Headers are found next to a file and from the resource folder.
- In C++ one file has the `Resource { }` block.
- In C# every `.cs` file is part of one program.
- In Blood every `.blood` file is part of the resource package.
- A Blood file can share `namespace resource`, or use its own and be called as `vehicles.spawn()`.
- Folders named `bin`, `obj`, `build` or starting with a dot are skipped.

One file also works: `./tools/build.ps1 resources/example/main.cpp` gives a `.wasm` next to it.

```
resources/
  trainer/
    resource.ini
    main.blood
    vehicles.blood
    weather.blood
    teleports/
      places.blood
```

On first use it downloads these into `build/`:

- [wasi-sdk](https://github.com/WebAssembly/wasi-sdk)
- [Blood](https://github.com/anomalyco/blood)

A `.cs` file also downloads the [.NET SDK](https://dotnet.microsoft.com/) and the wasi-sdk version .NET needs.

To use your own, set `WASI_SDK_PATH` or `BLOOD_PATH`.

### C++

```cpp
#include <scripthook.h>

Resource
{
        engine::log("example started");
        engine::setInterval(5000, [] {
                Vector3 at = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), 1);
                engine::log("the player is at", at.x, at.y, at.z);
        });
}
```

`<scripthook.h>` brings in the SDK and every native.

The `Resource` block runs once when the resource starts.

| Function | Does |
| --- | --- |
| `engine::log(...)` | Write to the log |
| `engine::warn(...)` | Write a warning |
| `engine::error(...)` | Write an error |
| `engine::notify(text)` | Show a banner |
| `engine::joaat(text)` | The hash of a name, such as a model |
| `engine::getGlobal<T>(script, offset)` | Read a script global, empty if it cannot be read |
| `engine::setGlobal(script, offset, value)` | Write a script global |
| `engine::nowMs()` | A clock in milliseconds |
| `engine::setTimeout(ms, fn)` | Run `fn` once after `ms` |
| `engine::setInterval(ms, fn)` | Run `fn` every `ms` |
| `engine::clearTimer(id)` | Stop a timer |
| `engine::onTick(fn)` | Run `fn` every frame |
| `engine::offTick(id)` | Stop a tick handler |
| `engine::onStop(fn)` | Run `fn` when the resource stops |
| `engine::onKeyDown(fn)` | Run `fn` with the key code when a key goes down |
| `engine::onKeyUp(fn)` | Run `fn` with the key code when a key goes up |
| `engine::isKeyDown(vk)` | Whether a key is held |
| `engine::isKeyJustPressed(vk)` | Whether a key went down this frame |
| `engine::isKeyJustReleased(vk)` | Whether a key came up this frame |
| `engine::mouseWheel()` | Wheel notches this frame, away from you above zero |
| `engine::mouseMoved()` | How far the mouse moved this frame, in its own counts |
| `engine::mousePosition()` | The pointer in the game window in pixels, empty if unknown |
| `engine::typedText()` | The characters typed this frame |
| `engine::on(name, fn)` | Listen to an event |
| `engine::once(name, fn)` | Listen to the next event only |
| `engine::emit(name, args...)` | Send an event to every resource |
| `engine::emitTo(resource, name, args...)` | Send an event to one resource |
| `engine::addExport(name, fn)` | Let other resources call `fn` |
| `engine::callExport(resource, name, args...)` | Call an export, returns a `Result` |
| `engine::getCurrentResourceName()` | The folder name of this resource |
| `engine::getResourceMetadata(resource, key)` | A `resource.ini` value, empty if missing |
| `engine::getInvokingResource()` | The resource that sent the event |
| `engine::storage::get(key)` | A kept value, empty if there is none, see [Storage](#storage) |
| `engine::storage::set(key, value)` | Keep a value, false past 1 MB |
| `engine::storage::remove(key)` | Forget a value |
| `engine::storage::clear()` | Forget every value |
| `engine::storage::count()` | How many keys are kept |
| `engine::storage::key(index)` | The key at an index, keys in byte order |
| `engine::onTaskEnd(task, fn)` | Run `fn` with a `TaskEnd` when a task ends |
| `engine::cancelTask(task)` | Ask the game to cancel a task |

`on` and `once` return a function that stops listening.

`Result` has `ok`, `value`, and an `error` when `ok` is false.

Handler arguments are converted to the types the handler takes:

```cpp
engine::on("greet", [](std::string who) {
        engine::log("greeted by", who);
});
```

An exception that leaves a handler is logged.

### Blood

```blood
namespace resource

pub struct State { every: u64 }

pub fn start() -> State needs { engine.Host } {
        engine.log("example started")
        State { every: engine.set_interval(5000) }
}

pub fn event(mut s: State, e: engine.Event) needs { engine.Host } {
        match e {
                .Timer { id } => {
                        if id == s.every {
                                let ped = player.player_ped_id()
                                engine.log("the player exists: ${ped.exists()}")
                        }
                }
                _ => {}
        }
}
```

`start` returns the state. `event` gets every event with that state.

Natives are lower case, such as `player.player_ped_id()`.

| Event | When |
| --- | --- |
| `.Tick` | Every frame *(`now`)* |
| `.Timer` | A timer fired *(`id`)* |
| `.Local` | An event arrived *(`name`, `args`)* |
| `.Export` | An export was called *(`name`, `args`, `caller`)* |
| `.KeyDown` | A key went down *(`key`)* |
| `.KeyUp` | A key went up *(`key`)* |
| `.TaskEnd` | A watched task ended *(`task`, `status`, `data`)* |
| `.Stop` | The resource is stopping |

Answer an `.Export` event with `engine.answer(value)`.

| Function | Does |
| --- | --- |
| `engine.log(text)` | Write to the log |
| `engine.warn(text)` | Write a warning |
| `engine.error(text)` | Write an error |
| `engine.notify(text)` | Show a banner |
| `engine.joaat(text)` | The hash of a name, such as a model |
| `engine.get_global_int(script, offset)` | Read a script global int |
| `engine.get_global_float(script, offset)` | Read a script global float |
| `engine.set_global_int(script, offset, value)` | Write a script global int |
| `engine.set_global_float(script, offset, value)` | Write a script global float |
| `engine.now_ms()` | A clock in milliseconds |
| `engine.set_timeout(ms)` | A `.Timer` event once after `ms` |
| `engine.set_interval(ms)` | A `.Timer` event every `ms` |
| `engine.clear_timer(id)` | Stop a timer |
| `engine.on(name)` | Listen to an event |
| `engine.once(name)` | Listen to the next event only |
| `engine.off(id)` | Stop listening |
| `engine.is_key_down(key)` | Whether a key is held |
| `engine.is_key_just_pressed(key)` | Whether a key went down this frame |
| `engine.is_key_just_released(key)` | Whether a key came up this frame |
| `engine.mouse_wheel()` | Wheel notches this frame, away from you above zero |
| `engine.mouse_moved()` | How far the mouse moved this frame, in its own counts |
| `engine.mouse_position()` | The pointer in the game window in pixels, `.None` if unknown |
| `engine.typed_text()` | The characters typed this frame |
| `engine.emit(name, args)` | Send an event to every resource |
| `engine.emit_to(resource, name, args)` | Send an event to one resource |
| `engine.add_export(name)` | Let other resources call `name` |
| `engine.call_export(resource, name, args)` | Call an export, returns an `Answer` |
| `engine.get_current_resource_name()` | The folder name of this resource |
| `engine.get_resource_metadata(resource, key)` | A `resource.ini` value, `.None` if missing |
| `engine.get_invoking_resource()` | The resource that sent the event |
| `engine.storage_get(key)` | A kept value, `.None` if there is none |
| `engine.storage_set(key, value)` | Keep a value, false past 1 MB |
| `engine.storage_remove(key)` | Forget a value |
| `engine.storage_clear()` | Forget every value |
| `engine.storage_count()` | How many keys are kept |
| `engine.storage_key(index)` | The key at an index, keys in byte order |
| `engine.watch_task(task)` | A `.TaskEnd` event when the task ends |
| `engine.cancel_task(task)` | Ask the game to cancel a task |
| `engine.task_bool(data)` | A task result as a boolean |
| `engine.task_int(data)` | A task result as an `i32` |
| `engine.task_wide(data)` | A task result as a `u64` |
| `engine.task_entity(data)` | A task result as an `Entity` |

`Answer` has `ok`, `value`, and a `code` and `message` when `ok` is false.

Values are `engine.Value`: text, numbers, booleans, arrays, maps, `Vector3` and `Entity`.

### C#

```csharp
public static class Resource {
        public static void Start()
        {
                Engine.Log("example started");
                Engine.SetInterval(5000, () => {
                        Vector3 at = ENTITY.GET_ENTITY_COORDS(PLAYER.PLAYER_PED_ID(), 1);
                        Engine.Log("the player is at", at);
                });
        }
}
```

The SDK and every native are built in. `Resource.Start` runs once when the resource starts.

The functions are the C++ ones in PascalCase, such as `Engine.SetInterval`.

Handler arguments are converted to the types the handler takes:

```csharp
Engine.On("greet", (string who) => Engine.Log("greeted by", who));
Engine.AddExport("hello", (string who) => "hello " + who);
```

`CallExport` returns a `Result` with `Ok`, `Value` and `Error`.

`GetResourceMetadata` and `GetGlobal<T>` return `null` when nothing is there.

An exception that leaves a handler is logged.

### C

A C resource uses the host imports directly:

```c
#include <stdint.h>
#include <string.h>

__attribute__((import_module("engine"), import_name("log"))) void engine_log(int32_t level, const char *text, uint32_t size);

__attribute__((export_name("__engine_start"))) void engine_start(void)
{
        const char *text = "example started";
        engine_log(0, text, (uint32_t)strlen(text));
}

__attribute__((export_name("__engine_tick"))) void engine_tick(int64_t now) { }
```

See [ctest](../ext/examples/resources/ctest/main.c) for natives from C.

### Standard output

- stdout goes to the log as info.
- stderr goes to the log as errors.
- The C++ SDK sends stdout at the end of each line.
- C without the SDK holds stdout until `fflush(stdout)`.
- For lines right away, call `setvbuf(stdout, NULL, _IOLBF, 0)` in `__engine_start`.

### Async natives

Some natives start a game task that ends frames later, such as `_UNNAMED::_0X8D3BF9249A7145EE`.

- Such a native returns a task number, or `0` when the task could not start.
- The scripthook makes the cancellation token and names the task type itself.
- Pass `0` for those two arguments, listed below.
- `onTaskEnd` runs once, with the status and the result.
- Status `5` is done, `6` is cancelled, `7` is faulted and `-1` means the task is gone.
- A resource holds up to 256 tasks, and the rest are refused.
- The tasks of a resource are let go when it stops, and cancelled if they are still running.

```cpp
uint64_t started = engine::nowMs();
int waited = _UNNAMED::_0X61AFCD525911DC6C(1, 2000, 0, 0);
engine::onTaskEnd(waited, [started](const engine::TaskEnd &end) {
        engine::log("task wait ended with status", end.status, "after", engine::nowMs() - started, "ms");
});
```

`TaskEnd` reads the result with `boolean()`, `integer()`, `wide()` or `entity()`, by what the native makes.

In C# they are the properties `Ok`, `Cancelled`, `Boolean`, `Integer`, `Wide` and `Entity`.

| Native | Token | Task type |
| --- | --- | --- |
| `_UNNAMED::_0X0565F19B487129C6` | `p9` | `p10` |
| `_UNNAMED::_0X0D705C30D6E46F42` | `p2` | `p3` |
| `_UNNAMED::_0X0DD97259FFBCB442` | `p1` | `p2` |
| `_UNNAMED::_0X2871A7B6560A108E` | `p9` | `p10` |
| `_UNNAMED::_0X28C06A9D385C0DAE` | `p5` | `p6` |
| `_UNNAMED::_0X369B62E9F091CA37` | `p18` | `p19` |
| `_UNNAMED::_0X38DF8677F06E106C` | `p6` | `p7` |
| `_UNNAMED::_0X3917CCB414B4228D` | `p4` | `p5` |
| `_UNNAMED::_0X42687BA33EC86A16` | `p1` | `p2` |
| `_UNNAMED::_0X5E25DF8A99A4AFA9` | `p14` | `p15` |
| `_UNNAMED::_0X60C8B2411C930723` | `p2` | `p3` |
| `_UNNAMED::_0X61AFCD525911DC6C` | `p2` | `p3` |
| `_UNNAMED::_0X62D7F2A8EC299D67` | `p8` | `p9` |
| `_UNNAMED::_0X6321D48241F15CF0` | `p2` | `p3` |
| `_UNNAMED::_0X6616897E9C93C20C` | `p1` | `p2` |
| `_UNNAMED::_0X6938061DC7C7076C` | `p1` | `p2` |
| `_UNNAMED::_0X7C6958A17E7DE0FA` | `p1` | `p2` |
| `_UNNAMED::_0X7CB2C44217AD78A0` | `p1` | `p2` |
| `_UNNAMED::_0X8028290CFD9E5C58` | `p5` | `p6` |
| `_UNNAMED::_0X84FAC91ED5FE7B56` | `p11` | `p12` |
| `_UNNAMED::_0X8D383C0A47FA2ECC` | `p2` | `p3` |
| `_UNNAMED::_0X8D3BF9249A7145EE` | `p1` | `p2` |
| `_UNNAMED::_0X9E4F889A82485E21` | `p1` | `p2` |
| `_UNNAMED::_0X9F27CDC3B3F9CCBF` | `p0` | `p1` |
| `_UNNAMED::_0XA0A1CFBB9A79C349` | `p4` | `p5` |
| `_UNNAMED::_0XA490361132B4E30A` | `p4` | `p5` |
| `_UNNAMED::_0XAAB1DA038E5C18C0` | `p3` | `p4` |
| `_UNNAMED::_0XAACEC5D9D51B3526` | `p1` | `p2` |
| `_UNNAMED::_0XAC4EF8F92E5C040C` | `p3` | `p4` |
| `_UNNAMED::_0XB5D931480F975EE7` | `p8` | `p9` |
| `_UNNAMED::_0XB776F68AB1521E6B` | `p2` | `p3` |
| `_UNNAMED::_0XBAE974AEF471004C` | `p5` | `p6` |
| `_UNNAMED::_0XBD5AB7AE2F0DABE6` | `p1` | `p2` |
| `_UNNAMED::_0XC1D326E309B1F532` | `p1` | `p2` |
| `_UNNAMED::_0XC362C39E29C959CE` | `p6` | `p7` |
| `_UNNAMED::_0XC3A8018F37C83A00` | `p10` | `p11` |
| `_UNNAMED::_0XC66E5C39D8F38065` | `p6` | `p7` |
| `_UNNAMED::_0XCAC8B3FE410DB19E` | `p3` | `p4` |
| `_UNNAMED::_0XCB938A84ADA7AA53` | `p2` | `p3` |
| `_UNNAMED::_0XCF902F3C2A90438D` | `p9` | `p10` |
| `_UNNAMED::_0XD4FDD90280068F62` | `p4` | `p5` |
| `_UNNAMED::_0XD726B338CE1546BF` | `p5` | `p6` |
| `_UNNAMED::_0XDA34BB10F77B476C` | `p1` | `p2` |
| `_UNNAMED::_0XDD0A6164C4CC9BD9` | `p3` | `p4` |
| `_UNNAMED::_0XDE519674CF96B70D` | `p5` | `p6` |
| `_UNNAMED::_0XE964952958DEF7B3` | `p12` | `p13` |
| `_UNNAMED::_0XEEE1A7927BDBDDFD` | `p4` | `p5` |
| `_UNNAMED::_0XF5232E6708E87849` | `p2` | `p3` |
| `_UNNAMED::_0XF6B90B9A3B4F8493` | `p7` | `p8` |
| `_UNNAMED::_0XF6BF758C39719D5A` | `p5` | `p6` |

### Storage

Each resource keeps text under keys of its own, from one run of the game to the next.

- A resource reads and writes only its own keys.
- Up to 1 MB of keys and values together, a `set` past that returns false and keeps what was there.
- A value is written to `storage/<folder>.dat` at most once a second, and when the resource stops or restarts.
- A game crash loses what was set in the last second.
- The keys go by the folder name, so a renamed resource starts with nothing kept.

In C# it is `Engine.Storage`: `Get`, `Set`, `Remove`, `Clear`, `Count` and `Key`.

### Native buffers

Some natives read or write more than 8 bytes behind one argument, such as a record of 48 bytes.

- Such an argument is an array of 8-byte cells.
- C++ takes `Any (&name)[6]`, C# `Any[]` and Blood `[u64]`.
- The scripthook copies in the bytes the native reads, and copies back the bytes it writes.
- A shorter array throws in C#, and a smaller buffer is refused.
- Other pointers, such as `int *` and `Vector3 *`, work as before.
- A `Vector3 *` the native reads gets the value it holds.

A resource that is not trusted is held to what the game code shows:

- It can only give buffers to pointers whose size is known from the game code.
- It can not give buffers the game reads game object addresses from.
- It can only pass `0` where a native takes a game object (`Any`).
- A `u64` argument is a plain 64-bit value, such as a 64-bit hash, and takes any value.

### Vectors and rotations

Every SDK has `Vector2`, `Vector3` and `Quaternion`, with the directions of the game.

- x is right, y is forward, z is up, and angles are radians.
- A heading turns from y towards -x.
- An entity at heading `h` looks along `(-sin h, cos h, 0)`.
- `fromEuler` takes the rotation of `QUATERNION_FROM_EULER_RADIANS`.

The names are the same everywhere: PascalCase in C#, snake_case in Blood.

- `Vector3`: `add`, `sub`, `scale`, `dot`, `cross`, `length`, `distance`
- `Vector3` also: `normalize`, `lerp`, `heading`, `angleTo`, `distance2d`
- `Vector3::fromHeading(heading, pitch)`, `Vector3::forward()`, `right()`, `up()`
- `Quaternion` from: `fromEuler`, `fromHeading`, `fromAxisAngle`, `fromTo`, `lookAt`
- `Quaternion`: `mul`, `rotate`, `conjugate`, `toEuler`, `slerp`, `forward`
- `math` *(`EngineMath` in C#)*: `clamp`, `lerp`, `wrapAngle`, `angleDifference`
- `math` also: `moveTowards`, `toWorld`, `toLocal`

### Keys

Keys use Windows virtual-key codes, such as `0x74` for F5.

Mouse buttons are keys too: `0x01` left, `0x02` right, `0x04` middle, `0x05` and `0x06` the side buttons.

- Keys, buttons, the wheel, mouse motion and typed text come from the messages of the game window.
- A press shorter than a frame still counts once.
- Keys read as up while the F7 console has focus.
- Keys also read as up while the game window is not in front.

### Script globals

Each game script has its own globals, at byte offsets in its data, such as offset `0` of `"shared"`.

A read or write is refused when the script is not loaded, or the offset is past its data.

### Events and exports

Events and exports work across languages.

- An event arrives on the next frame.
- An export call runs at once and returns its answer.
- A resource cannot call its own exports.
- Export calls nest at most 8 deep.

### Hot reload

The scripthook checks resources once a second:

- A changed resource restarts.
- A new resource starts.
- A deleted resource stops.

`restart <folder>` in the in-game console does the same by hand.

### Compile on change

In `resources/resources.ini`, you may set:

```ini
[developer]
sdk = C:/path/to/gtaviscripthook
```

The scripthook then compiles a resource when its source is newer than its `.wasm`:

- At game start and while the game runs, checked once a second.
- It builds the whole resource folder, as `tools/build.ps1` does.
- Any `.c`, `.cpp`, `.h`, `.hpp`, `.cs` or `.blood` file in the folder or its subfolders counts as a change.
- It runs `tools/build.ps1` of that SDK checkout, in the background, at low priority.
- Hot reload then restarts the resource.
- Compiler errors go to `scripthook.log` and the console.
- A failed build keeps the old `.wasm`, and the next save tries again.

The toolchains are the ones `tools/build.ps1` downloads into the SDK checkout.

### Costs

`cost` in the in-game console measures what each resource takes, for 5 s or the seconds given, up to 60.

- The time of its ticks, events and exports a frame, on average and at most.
- How much of that time is spent in natives, and how many natives were called.
- The memory it uses, of its limit.
- An export is counted for the resource that runs it, not the one that calls it.
- Nothing is measured outside a measurement.

The results are written to the console and `scripthook.log`.

### Natives in the console

`natives <filter>` lists the natives with the filter in their name:

```
natives GET_ENTITY_COORDS
Natives: ENTITY::GET_ENTITY_COORDS(Entity p0, int p1) -> Vector3
```

`native <name> [arguments]` calls a native on the next frame:

```
native GET_ENTITY_COORDS me true
Native: GET_ENTITY_COORDS(000200516b33417f8362671e4f8507c5, 1) -> -1337.477 8542.720 2.499
```

- `me` is the player ped.
- An entity is 32 hex digits.
- A vector is three numbers.
- `true` is 1 and `false` is 0.
- `#name` is the joaat hash of the name.
- Text goes in quotes.
- Pointers take a start value and are printed after the call.
- Async natives and natives with unverified pointer sizes are not called.

`trace <name>` logs up to 200 different calls game scripts make to a native.

`trace stop` ends it:

```
trace GET_ENTITY_COORDS
Trace: GET_ENTITY_COORDS(000200516b33417f8362671e4f8507c5, 1) -> -1337.477 8542.720 2.499, script thread 10
trace stop
Trace: GET_ENTITY_COORDS was called 286 times by game scripts, 2 different ways
```

`trace count [seconds]` lists the 40 natives game scripts call most, for 10 s or up to 60:

```
trace count 10
Trace: game scripts made 13244 native calls to 68 natives
Trace: 3005 PLAYER::PLAYER_PED_ID
```

- Calls from resources are not counted.
- `trace count` only sees natives that take the game native lock. Most do.
- `trace` says when a native can not be hooked.

`scripts [name or 0x hash]` lists the loaded game script programs:

```
scripts shared
Scripts: 0x08D17348 at 0x1512000000, 29308 types, 4 imports, 151 bytes of globals
Scripts: 1 of 10 loaded programs shown
```

Results go to the console and `scripthook.log`.

### Game script functions

Trusted resources can call functions of loaded game script programs.

A function is its program name and its code offset, as script decompiles show it:

```cpp
engine::ScriptCall call = engine::callScriptFunction("shared", 0x4620B6, { 5, 5 }, 1);
```

`0x4620B6` in `shared` compares two values, so `call.results[0]` is 1.

| Status | Meaning |
|---|---|
| `1` | It returned |
| `0` | The program is not loaded |
| `-1` | It did not return |
| `-2` | It can not be called now |
| `-3` | It faulted |

- Up to 32 argument cells and 32 result cells, 8 bytes each.
- C#: `Engine.CallScriptFunction(script, offset, args, results)`.
- Blood: `call_script_function(script, offset, args, result_count)`.
- An untrusted resource that calls one stops.

### Script function hooks

Trusted resources can run their own code in place of a game script function.

```cpp
int32_t hook = engine::hookScriptFunction("shared", 0x4620C1, 1, [](engine::ScriptHookCall &call) {
        call.results[0] = call.args[0] != call.args[1];
});
```

- The hook gets the arguments in `call.args` and sets `call.results`.
- The third argument is how many result cells the function gives, up to 32.
- It uses the game script patch: the function start becomes a jump to the scripthook.
- `unhookScriptFunction(hook)` puts the function back.
- A resource that stops or restarts loses its hooks.
- `hookScriptFunction` gives -1 and logs why when a function can not be hooked.
- C#: `Engine.HookScriptFunction(script, offset, results, call => ...)`.
- Blood: `hook_script_function(script, offset, result_count)`.
- Blood gets a `Hook` event and answers with `hook_answer(results)`.

A function can be hooked when:

- The offset is the start of a function.
- The function is at least 14 bytes long.
- No jump in the function lands in its first 14 bytes.
- It calls nothing in its first 14 bytes.
- Every instruction in it is one the scripthook knows.

Game scripts run on several threads, so a hook can run on any of them.

Hooks run one at a time.

A hook that can not run in 5 ms gives the last answer it gave.

A hook can also run before the function, which then runs as usual:

```cpp
engine::hookScriptFunctionBefore("shared", 0x4620B6, [](engine::ScriptHookCall &call) {
        call.args[1] = call.args[0];
});
```

- The hook can change `call.args`, and the function gets the changed arguments.
- It changes no game code, so any function can have one, short ones too.
- The game checks for these hooks at every function start while one is set.
- C#: `Engine.HookScriptFunctionBefore(script, offset, call => ...)`.
- Blood: `hook_script_function_before(script, offset)`, and `hook_answer(args)` changes the arguments.
- A before hook that can not run lets the function run with its own arguments.

The example in `ext/examples/resources/hookstest` hooks `shared` `0x4620C1` and `0x4620B6`.

### Game memory

Trusted resources can read and write game memory and call game functions.

```cpp
engine::GameImage image = engine::gameImage();
uint64_t at = engine::findPattern("44 8B 0A 4C 8B 81 E8 ?? ?? ?? ??");
std::optional<uint32_t> value = engine::readMemory<uint32_t>(image.base + 0x9DF7860);
engine::FunctionResult power = engine::callFunction(image.base + 0x5F407A0, 2.0, 10.0);
```

| Function | What it does |
|---|---|
| `gameImage()` | The game base address and image size |
| `readMemory<T>(address)` | Reads, nothing when unreadable |
| `readBytes(address, size)` | The same for bytes |
| `writeMemory<T>(address, value)` | Writes, also into code |
| `writeBytes(address, bytes)` | The same for bytes |
| `findPattern(pattern, index, from, size)` | The nth match, `?` for any byte, 0 for none |
| `resolveRelative(address, offset, length)` | Where a relative `call`, `jmp` or `lea` points |
| `callFunction(address, args...)` | Calls a game function and gives its status, `value` and `xmm` |

- `findPattern` searches the game image when `from` and `size` are 0.
- `callFunction` takes up to 16 numbers, floats and game addresses as `uint64_t`.
- Floats and doubles in the first 4 arguments go in xmm registers, the rest on the stack.
- `asFloat()` and `asDouble()` read a float result.
- A status of 1 means it returned, 0 that it was not called, -3 that it faulted.
- A fault in a game function can pass through the engine crash fixes first.
- Reads and writes take up to 1 MB at a time.
- C#: `Engine.ReadMemory<T>`, `WriteMemory<T>`, `FindPattern`, `ResolveRelative`.
- C#: `Engine.CallFunction(address, args)`.
- Blood: `read_memory`, `read_u64`, `read_u32`, `read_f32` and their `write_` versions.
- Blood: `find_pattern`, `find_pattern_in`, `resolve_relative`, `call_function(address, args, xmm_mask)`.
- An untrusted resource that uses any of them stops.

The example in `ext/examples/resources/memorytest` checks each one against known places in the game.

### Load order

`resources/resources.ini`:

```ini
[resources]
order = core, example
disable = old
```

Resources not in `order` load after, in alphabetical order.

A resource always starts after the resources in its `depends`.
