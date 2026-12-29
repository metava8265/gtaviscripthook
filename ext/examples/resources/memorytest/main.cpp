#include <scripthook.h>

Resource
{
        engine::GameImage image = engine::gameImage();
        engine::log("game image at", image.base, "size", image.size);
        uint64_t started = engine::nowMs();
        uint64_t patch = engine::findPattern("44 8B 0A 4C 8B 81 E8 00 00 00 47 0F B7 54 08 10");
        engine::log("pattern scan took", engine::nowMs() - started, "ms");
        engine::log("script patch function found where expected", patch == image.base + 0x3E09AB0);
        started = engine::nowMs();
        uint64_t wild = engine::findPattern("4C 03 3D ?? ?? ?? ?? 48 8B 54 24 50");
        engine::log("wildcard scan took", engine::nowMs() - started, "ms");
        engine::log("wildcard pattern found at game +", wild ? wild - image.base : 0);
        uint64_t slot = engine::resolveRelative(image.base + 0x3DE745C, 3, 7);
        std::optional<uint64_t> nativeBase = engine::readMemory<uint64_t>(slot);
        engine::log("native base slot resolved where expected", slot == image.base + 0x98C1810, "holds the game base", nativeBase && *nativeBase == image.base);
        std::vector<uint8_t> before = engine::readBytes(patch, 8);
        bool written = engine::writeBytes(patch, before);
        bool same = engine::readBytes(patch, 8) == before && before.size() == 8;
        engine::log("code page write back", written, "unchanged", same);
        engine::FunctionResult power = engine::callFunction(image.base + 0x5F407A0, 2.0, 10.0);
        engine::log("pow(2, 10) status", power.status, "gave", power.asDouble());
        engine::FunctionResult powerFloat = engine::callFunction(image.base + 0x5F408B0, 2.0f, 8.0f);
        engine::log("powf(2, 8) status", powerFloat.status, "gave", powerFloat.asFloat());
        engine::FunctionResult program = engine::callFunction(image.base + 0x52FFC50, 0x08D17348u);
        std::optional<uint32_t> hash = engine::readMemory<uint32_t>(program.value + 0x10);
        engine::log("program lookup status", program.status, "found shared", hash && *hash == 0x08D17348u);
        engine::log("reading address 0x10 works", engine::readMemory<uint64_t>(0x10).has_value(), "calling address 0 gives status", engine::callFunction(0).status);
}
