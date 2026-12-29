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

- `PED::_CHANGE_PED_DEFERRED_VALUE` is refused for every resource, since the game writes through its buffer after the call.
- `_INVOKE_SCRIPT_THREAD_METHOD` runs a game script function, so it takes `trusted = true`.

Only trust a resource you wrote or read.

Other keys are metadata, such as `version` or `author`.

An empty resource name reads the metadata of the resource asking.

### Building

```powershell
./tools/build.ps1 resources/example/main.cpp
```

This compiles one `.c`, `.cpp`, `.blood` or `.cs` file into a `.wasm` next to it.

On first use it downloads [wasi-sdk](https://github.com/WebAssembly/wasi-sdk) and [Blood](https://github.com/anomalyco/blood) into `build/`.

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
| `engine::onTaskEnd(task, fn)` | Run `fn` with a `TaskEnd` when a task ends, see [Async natives](#async-natives) |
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

See [hooktest](../ext/examples/resources/hooktest/main.c) for natives from C.

### Standard output

- stdout goes to the log as info.
- stderr goes to the log as errors.
- The C++ SDK sends stdout at the end of each line.
- C without the SDK holds stdout until `fflush(stdout)`, or call `setvbuf(stdout, NULL, _IOLBF, 0)` in `__engine_start`.

### Async natives

Some natives start a game task that ends frames later, such as `REQUEST_MODEL_ASYNC`.

- Such a native returns a task number, or `0` when the task could not start.
- The scripthook makes the cancellation token and names the task type itself.
- Pass `0` for those two arguments, listed below.
- `onTaskEnd` runs once, with the status and the result.
- Status `5` is done, `6` is cancelled, `7` is faulted and `-1` means the task is gone.
- A resource holds up to 256 tasks, and the rest are refused.
- The tasks of a resource are let go when it stops, and cancelled if they are still running.

```cpp
uint64_t started = engine::nowMs();
int waited = _UNNAMED::_START_SCRIPT_TIMER(1, 2000, 0, 0);
engine::onTaskEnd(waited, [started](const engine::TaskEnd &end) {
        engine::log("task wait ended with status", end.status, "after", engine::nowMs() - started, "ms");
});
```

`TaskEnd` reads the result with `boolean()`, `integer()`, `wide()` or `entity()`, by what the native makes.

In C# they are the properties `Ok`, `Cancelled`, `Boolean`, `Integer`, `Wide` and `Entity`.

| Native | Token | Task type |
| --- | --- | --- |
| `AUDIO::_CREATE_ASYNC_PED_INSIDE_VEHICLE` | `any6` | `i7` |
| `OBJECT::VI_CREATE_OBJECT_ASYNC` | `any8` | `i9` |
| `PED::CREATE_PED_ASYNC_V4` | `any9` | `i10` |
| `PED::CREATE_PED` | `any10` | `i11` |
| `PED::VI_CREATE_PED_ASYNC` | `any11` | `i12` |
| `PED::_CREATE_PED_POPULATION_SET` | `any9` | `i10` |
| `PED::_CREATE_PED` | `any9` | `i10` |
| `PLAYER::_LOAD_SCRIPT_MODULE_ASYNC` | `any0` | `i1` |
| `PLAYER::_REQUEST_OUTFIT_FOR_BODY_TYPE_FROM_KIT` | `any4` | `i5` |
| `PLAYER::_REQUEST_OUTFIT_FOR_PED_FROM_KIT` | `any3` | `i4` |
| `PLAYER::_REQUEST_OUTFIT_FROM_MODEL` | `any2` | `i3` |
| `PLAYER::_REQUEST_OUTFIT_FROM_PED` | `any2` | `i3` |
| `PLAYER::_REQUEST_OUTFIT_HASH_FOR_BODY_TYPE` | `any3` | `i4` |
| `PLAYER::_REQUEST_OUTFIT_NAMED` | `any1` | `i2` |
| `VEHICLE::SELECT_WORLD_EVENT_ASYNC` | `any1` | `i2` |
| `VEHICLE::VI_CREATE_VEHICLE_ASYNC` | `any12` | `i13` |
| `WEAPON::VI_CREATE_WORLD_ITEM_ASYNC` | `any18` | `i19` |
| `WEAPON::VI_GIVE_ITEM_TO_PED_ASYNC` | `any7` | `i8` |
| `_UNNAMED::BUILD_DYNAMIC_OUTFIT_ASYNC` | `any5` | `i6` |
| `_UNNAMED::BUILD_DYNAMIC_OUTFIT_WITH_ITEMS_ASYNC` | `any4` | `i5` |
| `_UNNAMED::CLONE_PED` | `any5` | `i6` |
| `_UNNAMED::CREATE_COMPLETED_TRUE_TASK_WITH_RESERVED_ARGS` | `any3` | `i4` |
| `_UNNAMED::CREATE_CONTEXT_PED_ASYNC` | `p5` | `p6` |
| `_UNNAMED::CREATE_CONTEXT_VEHICLE_ASYNC` | `p5` | `p6` |
| `_UNNAMED::CREATE_OBJECT` | `p8` | `p9` |
| `_UNNAMED::GET_VEHICLE_RATINGS_ASYNC` | `any4` | `i5` |
| `_UNNAMED::GIVE_LOADOUT_TO_PED` | `any3` | `i4` |
| `_UNNAMED::QUEUE_KEYED_NETWORK_REQUEST_ASYNC` | `any2` | `i3` |
| `_UNNAMED::QUEUE_SCOPED_DESCRIPTOR_REQUEST_ASYNC` | `any2` | `i3` |
| `_UNNAMED::REQUEST_DYNAMIC_OUTFIT_FROM_ITEM_ASYNC` | `any1` | `i2` |
| `_UNNAMED::REQUEST_KEYED_STREAMING_RESOURCE_ASYNC` | `any1` | `i2` |
| `_UNNAMED::REQUEST_MODEL_ASYNC` | `any1` | `i2` |
| `_UNNAMED::WAIT_FOR_SCRIPT_OWNED_OPERATION_ASYNC` | `any1` | `i2` |
| `_UNNAMED::_ADD_INVENTORY_ITEM_TO_PED` | `any2` | `i3` |
| `_UNNAMED::_CHANGE_PLAYER_PERSCHAR_ASYNC` | `any4` | `i5` |
| `_UNNAMED::_CLONE_PED_ASYNC` | `any5` | `i6` |
| `_UNNAMED::_CREATE_KIT_OBJECT_ASYNC` | `p6` | `p7` |
| `_UNNAMED::_CREATE_PICKUP_OBJECT_ASYNC` | `any14` | `i15` |
| `_UNNAMED::_CREATE_VEHICLE_ASYNC` | `p5` | `p6` |
| `_UNNAMED::_FIND_BEST_RESPAWN_POINT_ASYNC` | `p6` | `p7` |
| `_UNNAMED::_FORCE_POPULATION_REFRESH_AT_COORDS_TASK` | `any2` | `i3` |
| `_UNNAMED::_FORCE_POPULATION_REFRESH_TASK` | `any1` | `i2` |
| `_UNNAMED::_FORCE_SPAWN_PERSCHAR_ASYNC` | `any1` | `i2` |
| `_UNNAMED::_INVENTORY_LOOKUP_ITEMS_ASYNC` | `any4` | `i5` |
| `_UNNAMED::_REQUEST_NAMED_PTFX_ASSET_ASYNC` | `any1` | `i2` |
| `_UNNAMED::_REQUEST_TEXTURE_DICTS_ASYNC` | `any1` | `i2` |
| `_UNNAMED::_SAVEGAME_AWAIT_PERSCHAR` | `any2` | `i3` |
| `_UNNAMED::_SAVEGAME_WAIT_FOR_PLAYER_PERSCHAR` | `any1` | `i2` |
| `_UNNAMED::_START_SCRIPT_TIMER` | `any2` | `i3` |
| `_UNNAMED::_TEXT_BLOCK_REQUEST_ASYNC` | `any1` | `i2` |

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

- Such an argument is an array of cells, 8 bytes each: `Any (&name)[6]` in C++, `Any[]` in C# and `[u64]` in Blood.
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
- Keys read as up, and nothing moves or is typed, while the F7 console has focus or the game window is not in front.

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

### Load order

`resources/resources.ini`:

```ini
[resources]
order = core, example
disable = old
```

Resources not in `order` load after, in alphabetical order.
