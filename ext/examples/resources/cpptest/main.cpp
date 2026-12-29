#include <scripthook.h>

Resource
{
        engine::log("cpptest started as", engine::getCurrentResourceName());
        engine::log("version", engine::getResourceMetadata("", "version").value_or("none"), "author", engine::getResourceMetadata("", "author").value_or("none"), "bloodtest version", engine::getResourceMetadata("bloodtest", "version").value_or("none"), "missing", engine::getResourceMetadata("", "missing").value_or("none"));
        engine::log("joaat adder", engine::joaat("adder"), "_0X36D40BF6D8EA1B16 adder", (uint32_t)_UNNAMED::_0X36D40BF6D8EA1B16("adder"));
        Vector3 at{ 1.0f, 2.0f, 3.0f };
        Quaternion turned = Quaternion::fromEuler({ 0.1f, 0.2f, 0.3f });
        engine::log("math len", at.length(), "heading", at.heading(), "euler", turned.toEuler(), "world", engine::math::toWorld(at, Quaternion::fromHeading(1.5707963f), Vector3::forward()), "wrap", engine::math::wrapAngle(7.0f), "slerp", turned.slerp(Quaternion{}, 0.5f).w, "look", Quaternion::lookAt(Vector3::right()).z);
        engine::onKeyDown([](int vk) {
                if (vk == 0x74) {
                        engine::log("cpptest saw F5");
                }
        });
        engine::onStop([] {
                engine::log("cpptest stopped");
        });
        uint64_t started = engine::nowMs();
        int waited = _UNNAMED::_0X61AFCD525911DC6C(1, 2000, 0, 0);
        engine::onTaskEnd(waited, [started](const engine::TaskEnd &end) {
                engine::log("task wait ended with status", end.status, "after", engine::nowMs() - started, "ms");
        });
        int held = _UNNAMED::_0X61AFCD525911DC6C(1, 60000, 0, 0);
        engine::onTaskEnd(held, [](const engine::TaskEnd &end) {
                engine::log("task cancel ended with status", end.status);
        });
        engine::setTimeout(1000, [held] {
                engine::log("task cancel asked", engine::cancelTask(held));
        });
        int clone = _UNNAMED::_0X8028290CFD9E5C58(PLAYER::PLAYER_PED_ID(), 0, 1, 0, 1, 0, 0);
        engine::onTaskEnd(clone, [](const engine::TaskEnd &end) {
                engine::log("task clone ended with status", end.status, "bytes", end.data.size(), "ped", end.entity(), "exists", ENTITY::DOES_ENTITY_EXIST(end.entity()));
                Entity ped = end.entity();
                Any held[2] = { ped.words[0], ped.words[1] };
                PED::DELETE_PED(held);
                engine::log("clone deleted, exists", ENTITY::DOES_ENTITY_EXIST(ped), "handle now", held[0], held[1]);
        });
        engine::log("task numbers", waited, held, clone);
        int runs = std::stoi(engine::storage::get("runs").value_or("0")) + 1;
        engine::log("storage runs", runs, "kept", engine::storage::set("runs", std::to_string(runs)), "keys", engine::storage::count(), "first key", engine::storage::key(0).value_or("none"));
        engine::addExport("position", [] {
                return ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), 1);
        });
        engine::on("greet", [](std::string who) {
                engine::log("greeted by", who, "from", engine::getInvokingResource());
        });
        engine::on("fromDotnet", [](Vector3 at, Entity who, int number, std::string text) {
                engine::log("dotnettest sent", at, who, number, text);
        });
        engine::setInterval(5000, [] {
                engine::Result hello = engine::callExport("dotnettest", "hello", "cpptest");
                engine::log("dotnettest's hello export answered", hello.ok ? hello.value.asText() : hello.error);
                engine::log("this script hash", (uint32_t)SCRIPT::GET_HASH_OF_THIS_SCRIPT_NAME(), "shared is", engine::joaat("shared"), "thread", SCRIPT::GET_ID_OF_THIS_THREAD());
                engine::Result pong = engine::callExport("bloodtest", "ping");
                engine::log("bloodtest's ping export answered", pong.ok ? pong.value.asText() : pong.error);
                std::optional<int> shared = engine::getGlobal<int>("shared", 0);
                engine::log("shared global 0", shared ? std::to_string(*shared) : "unreadable");
        });
}
