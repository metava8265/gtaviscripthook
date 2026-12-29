#include <scripthook.h>

static uint64_t calls = 0;

Resource
{
        engine::ScriptCall before = engine::callScriptFunction("shared", 0x4620C1, { 12345, 777 }, 1);
        engine::log("before the hook shared 0x4620C1(12345, 777) gave", before.results[0]);
        int32_t hook = engine::hookScriptFunction("shared", 0x4620C1, 1, [](engine::ScriptHookCall &call) {
                calls++;
                int32_t a = (int32_t)call.args[0];
                int32_t b = (int32_t)call.args[1];
                call.results[0] = a == 12345 && b == 777 ? 42 : a != b;
        });
        engine::log("hook", hook);
        for (auto [a, b] : { std::pair<uint64_t, uint64_t>{ 12345, 777 }, { 5, 5 }, { 5, 6 } }) {
                engine::ScriptCall during = engine::callScriptFunction("shared", 0x4620C1, { a, b }, 1);
                engine::log("hooked shared 0x4620C1(", a, b, ") gave", during.results[0]);
        }
        engine::ScriptCall tooShort = engine::callScriptFunction("shared", 0x4620B6, { 1, 1 }, 1);
        engine::log("shared 0x4620B6 still answers", tooShort.results[0], "and hooking it gives", engine::hookScriptFunction("shared", 0x4620B6, 1, [](engine::ScriptHookCall &) {}));
        engine::setTimeout(30000, [hook] {
                engine::log("in 30 s the hook ran", calls, "times, unhooked", engine::unhookScriptFunction(hook));
                engine::ScriptCall after = engine::callScriptFunction("shared", 0x4620C1, { 12345, 777 }, 1);
                engine::log("after the hook shared 0x4620C1(12345, 777) gave", after.results[0]);
        });
}
