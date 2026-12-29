#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

extern "C" {
        __attribute__((import_module("engine"), import_name("log"))) void __engine_log(int32_t level, const char *text, uint32_t size);
        __attribute__((import_module("engine"), import_name("now"))) int64_t __engine_now();
        __attribute__((import_module("engine"), import_name("native"))) int32_t __engine_native(uint64_t hash, const uint64_t *args, uint32_t count, uint32_t outs, uint64_t *results, uint32_t room);
        __attribute__((import_module("engine"), import_name("native_text"))) void __engine_native_text(uint32_t index, const char *text, uint32_t size);
        __attribute__((import_module("engine"), import_name("native_ref"))) void __engine_native_ref(uint32_t index, void *data, uint32_t size);
        __attribute__((import_module("engine"), import_name("notify"))) void __engine_notify(const char *text, uint32_t size);
        __attribute__((import_module("engine"), import_name("emit"))) int32_t __engine_emit(const char *to, uint32_t to_size, const char *name, uint32_t name_size, const char *data, uint32_t data_size);
        __attribute__((import_module("engine"), import_name("next_event"))) int32_t __engine_next_event(char *out, uint32_t room);
        __attribute__((import_module("engine"), import_name("export_call"))) int32_t __engine_export_call(const char *resource, uint32_t resource_size, const char *name, uint32_t name_size, const char *data, uint32_t data_size);
        __attribute__((import_module("engine"), import_name("export_args"))) int32_t __engine_export_args(char *out, uint32_t room);
        __attribute__((import_module("engine"), import_name("export_return"))) void __engine_export_return(int32_t ok, const char *data, uint32_t size);
        __attribute__((import_module("engine"), import_name("export_result"))) int32_t __engine_export_result(char *out, uint32_t room);
        __attribute__((import_module("engine"), import_name("input"))) int32_t __engine_input(void *out, uint32_t room);
        __attribute__((import_module("engine"), import_name("storage_get"))) int32_t __engine_storage_get(const char *key, uint32_t key_size, char *out, uint32_t room);
        __attribute__((import_module("engine"), import_name("storage_set"))) int32_t __engine_storage_set(const char *key, uint32_t key_size, const char *value, uint32_t value_size);
        __attribute__((import_module("engine"), import_name("storage_remove"))) int32_t __engine_storage_remove(const char *key, uint32_t key_size);
        __attribute__((import_module("engine"), import_name("storage_clear"))) void __engine_storage_clear();
        __attribute__((import_module("engine"), import_name("storage_count"))) int32_t __engine_storage_count();
        __attribute__((import_module("engine"), import_name("storage_key"))) int32_t __engine_storage_key(uint32_t index, char *out, uint32_t room);
        __attribute__((import_module("engine"), import_name("resource_name"))) int32_t __engine_resource_name(char *out, uint32_t room);
        __attribute__((import_module("engine"), import_name("metadata"))) int32_t __engine_metadata(const char *resource, uint32_t resource_size, const char *key, uint32_t key_size, char *out, uint32_t room);
        __attribute__((import_module("engine"), import_name("global"))) int32_t __engine_global(uint32_t hash, uint32_t offset, void *data, uint32_t width, int32_t write);
        __attribute__((import_module("engine"), import_name("script_call"))) int32_t __engine_script_call(uint32_t hash, uint32_t offset, const void *args, uint32_t argsSize, void *results, uint32_t resultsSize);
        __attribute__((import_module("engine"), import_name("script_hook"))) int32_t __engine_script_hook(uint32_t hash, uint32_t offset, uint32_t results);
        __attribute__((import_module("engine"), import_name("script_hook_before"))) int32_t __engine_script_hook_before(uint32_t hash, uint32_t offset);
        __attribute__((import_module("engine"), import_name("script_unhook"))) int32_t __engine_script_unhook(int32_t hook);
        __attribute__((import_module("engine"), import_name("hook_args"))) int32_t __engine_hook_args(void *out, uint32_t room);
        __attribute__((import_module("engine"), import_name("hook_return"))) void __engine_hook_return(const void *results, uint32_t size);
        __attribute__((import_module("engine"), import_name("game_image"))) int32_t __engine_game_image(void *out, uint32_t room);
        __attribute__((import_module("engine"), import_name("memory_read"))) int32_t __engine_memory_read(uint64_t address, void *out, uint32_t size);
        __attribute__((import_module("engine"), import_name("memory_write"))) int32_t __engine_memory_write(uint64_t address, const void *data, uint32_t size);
        __attribute__((import_module("engine"), import_name("memory_find"))) uint64_t __engine_memory_find(const char *pattern, uint32_t length, uint32_t index, uint64_t from, uint64_t size);
        __attribute__((import_module("engine"), import_name("function_call"))) int32_t __engine_function_call(uint64_t address, const void *args, uint32_t count, uint32_t xmmMask, void *out, uint32_t room);
        __attribute__((import_module("engine"), import_name("task_status"))) int32_t __engine_task_status(int32_t task);
        __attribute__((import_module("engine"), import_name("task_result"))) int32_t __engine_task_result(int32_t task, uint8_t *out, uint32_t room);
        __attribute__((import_module("engine"), import_name("task_cancel"))) int32_t __engine_task_cancel(int32_t task);
        __attribute__((import_module("engine"), import_name("task_free"))) void __engine_task_free(int32_t task);
}

using Any = uint64_t;

struct Entity {
        uint64_t words[2] = { 0, 0 };

        explicit operator bool() const
        {
                return words[0] != 0 || words[1] != 0;
        }

        bool operator==(const Entity &other) const = default;
};

struct Vector2 {
        float x = 0.0f;
        float y = 0.0f;

        static Vector2 fromHeading(float heading)
        {
                return { -std::sin(heading), std::cos(heading) };
        }

        Vector2 add(const Vector2 &b) const
        {
                return { x + b.x, y + b.y };
        }

        Vector2 sub(const Vector2 &b) const
        {
                return { x - b.x, y - b.y };
        }

        Vector2 scale(float by) const
        {
                return { x * by, y * by };
        }

        Vector2 neg() const
        {
                return { -x, -y };
        }

        float dot(const Vector2 &b) const
        {
                return x * b.x + y * b.y;
        }

        float lengthSquared() const
        {
                return x * x + y * y;
        }

        float length() const
        {
                return std::sqrt(lengthSquared());
        }

        float distance(const Vector2 &b) const
        {
                return sub(b).length();
        }

        Vector2 normalize() const
        {
                float size = length();
                return size > 0.0f ? scale(1.0f / size) : Vector2{};
        }

        Vector2 lerp(const Vector2 &b, float t) const
        {
                return { x + (b.x - x) * t, y + (b.y - y) * t };
        }

        bool equals(const Vector2 &b, float tolerance = 1e-6f) const
        {
                return std::fabs(x - b.x) <= tolerance && std::fabs(y - b.y) <= tolerance;
        }

        float heading() const
        {
                float angle = std::atan2(-x, y);
                return angle < 0.0f ? angle + 6.2831853f : angle;
        }
};

struct Vector3 {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;

        static Vector3 right()
        {
                return { 1.0f, 0.0f, 0.0f };
        }

        static Vector3 forward()
        {
                return { 0.0f, 1.0f, 0.0f };
        }

        static Vector3 up()
        {
                return { 0.0f, 0.0f, 1.0f };
        }

        static Vector3 fromHeading(float heading, float pitch = 0.0f)
        {
                float flat = std::cos(pitch);
                return { -std::sin(heading) * flat, std::cos(heading) * flat, std::sin(pitch) };
        }

        Vector3 add(const Vector3 &b) const
        {
                return { x + b.x, y + b.y, z + b.z };
        }

        Vector3 sub(const Vector3 &b) const
        {
                return { x - b.x, y - b.y, z - b.z };
        }

        Vector3 scale(float by) const
        {
                return { x * by, y * by, z * by };
        }

        Vector3 neg() const
        {
                return { -x, -y, -z };
        }

        float dot(const Vector3 &b) const
        {
                return x * b.x + y * b.y + z * b.z;
        }

        Vector3 cross(const Vector3 &b) const
        {
                return { y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x };
        }

        float lengthSquared() const
        {
                return x * x + y * y + z * z;
        }

        float length() const
        {
                return std::sqrt(lengthSquared());
        }

        float distanceSquared(const Vector3 &b) const
        {
                return sub(b).lengthSquared();
        }

        float distance(const Vector3 &b) const
        {
                return std::sqrt(distanceSquared(b));
        }

        float distance2d(const Vector3 &b) const
        {
                return std::sqrt((x - b.x) * (x - b.x) + (y - b.y) * (y - b.y));
        }

        Vector3 normalize() const
        {
                float size = length();
                return size > 0.0f ? scale(1.0f / size) : Vector3{};
        }

        Vector3 lerp(const Vector3 &b, float t) const
        {
                return { x + (b.x - x) * t, y + (b.y - y) * t, z + (b.z - z) * t };
        }

        bool equals(const Vector3 &b, float tolerance = 1e-6f) const
        {
                return std::fabs(x - b.x) <= tolerance && std::fabs(y - b.y) <= tolerance && std::fabs(z - b.z) <= tolerance;
        }

        float angleTo(const Vector3 &b) const
        {
                float lengths = std::sqrt(lengthSquared() * b.lengthSquared());
                return lengths > 0.0f ? std::acos(std::fmin(1.0f, std::fmax(-1.0f, dot(b) / lengths))) : 0.0f;
        }

        float heading() const
        {
                return Vector2{ x, y }.heading();
        }
};

struct Quaternion {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 1.0f;

        static Quaternion fromAxisAngle(const Vector3 &axis, float angle)
        {
                Vector3 unit = axis.normalize();
                float sine = std::sin(angle / 2.0f);
                return { unit.x * sine, unit.y * sine, unit.z * sine, std::cos(angle / 2.0f) };
        }

        static Quaternion fromHeading(float heading)
        {
                return { 0.0f, 0.0f, std::sin(heading / 2.0f), std::cos(heading / 2.0f) };
        }

        static Quaternion fromEuler(const Vector3 &rotation)
        {
                float sx = std::sin(rotation.x / 2.0f);
                float cx = std::cos(rotation.x / 2.0f);
                float sy = std::sin(rotation.y / 2.0f);
                float cy = std::cos(rotation.y / 2.0f);
                float sz = std::sin(rotation.z / 2.0f);
                float cz = std::cos(rotation.z / 2.0f);
                return { cz * sx * cy - sz * cx * sy, cz * cx * sy + sz * sx * cy, cz * sx * sy + sz * cx * cy, cz * cx * cy - sz * sx * sy };
        }

        static Quaternion fromTo(const Vector3 &from, const Vector3 &to)
        {
                Vector3 a = from.normalize();
                Vector3 b = to.normalize();
                float cosine = a.dot(b);
                if (cosine < -0.999999f) {
                        return fromAxisAngle(std::fabs(a.x) < 0.9f ? a.cross(Vector3::right()) : a.cross(Vector3::forward()), 3.14159265f);
                }
                Vector3 axis = a.cross(b);
                return Quaternion{ axis.x, axis.y, axis.z, 1.0f + cosine }.normalize();
        }

        static Quaternion lookAt(const Vector3 &direction, const Vector3 &upward = Vector3::up())
        {
                Vector3 forward = direction.normalize();
                Vector3 right = forward.cross(upward).normalize();
                if (right.lengthSquared() == 0.0f) {
                        return fromTo(Vector3::forward(), forward);
                }
                Vector3 above = right.cross(forward);
                float trace = right.x + forward.y + above.z;
                if (trace > 0.0f) {
                        float s = 2.0f * std::sqrt(trace + 1.0f);
                        return { (forward.z - above.y) / s, (above.x - right.z) / s, (right.y - forward.x) / s, s / 4.0f };
                }
                if (right.x > forward.y && right.x > above.z) {
                        float s = 2.0f * std::sqrt(1.0f + right.x - forward.y - above.z);
                        return { s / 4.0f, (forward.x + right.y) / s, (above.x + right.z) / s, (forward.z - above.y) / s };
                }
                if (forward.y > above.z) {
                        float s = 2.0f * std::sqrt(1.0f + forward.y - right.x - above.z);
                        return { (forward.x + right.y) / s, s / 4.0f, (above.y + forward.z) / s, (above.x - right.z) / s };
                }
                float s = 2.0f * std::sqrt(1.0f + above.z - right.x - forward.y);
                return { (above.x + right.z) / s, (above.y + forward.z) / s, s / 4.0f, (right.y - forward.x) / s };
        }

        Quaternion mul(const Quaternion &b) const
        {
                return { w * b.x + x * b.w + y * b.z - z * b.y, w * b.y - x * b.z + y * b.w + z * b.x, w * b.z + x * b.y - y * b.x + z * b.w, w * b.w - x * b.x - y * b.y - z * b.z };
        }

        Quaternion conjugate() const
        {
                return { -x, -y, -z, w };
        }

        float dot(const Quaternion &b) const
        {
                return x * b.x + y * b.y + z * b.z + w * b.w;
        }

        Quaternion inverse() const
        {
                float squared = dot(*this);
                return { -x / squared, -y / squared, -z / squared, w / squared };
        }

        float length() const
        {
                return std::sqrt(dot(*this));
        }

        Quaternion normalize() const
        {
                float size = length();
                return size == 0.0f ? Quaternion{} : Quaternion{ x / size, y / size, z / size, w / size };
        }

        Vector3 rotate(const Vector3 &v) const
        {
                float tx = 2.0f * (y * v.z - z * v.y);
                float ty = 2.0f * (z * v.x - x * v.z);
                float tz = 2.0f * (x * v.y - y * v.x);
                return { v.x + w * tx + (y * tz - z * ty), v.y + w * ty + (z * tx - x * tz), v.z + w * tz + (x * ty - y * tx) };
        }

        Vector3 right() const
        {
                return { 1.0f - 2.0f * (y * y + z * z), 2.0f * (x * y + w * z), 2.0f * (x * z - w * y) };
        }

        Vector3 forward() const
        {
                return { 2.0f * (x * y - w * z), 1.0f - 2.0f * (x * x + z * z), 2.0f * (y * z + w * x) };
        }

        Vector3 up() const
        {
                return { 2.0f * (x * z + w * y), 2.0f * (y * z - w * x), 1.0f - 2.0f * (x * x + y * y) };
        }

        Vector3 toEuler() const
        {
                float pitch = std::fmax(-1.0f, std::fmin(1.0f, 2.0f * (y * z + w * x)));
                if (std::fabs(pitch) > 0.999999f) {
                        return { std::asin(pitch), 0.0f, std::atan2(2.0f * (x * y + w * z), 1.0f - 2.0f * (y * y + z * z)) };
                }
                return { std::asin(pitch), std::atan2(-2.0f * (x * z - w * y), 1.0f - 2.0f * (x * x + y * y)), std::atan2(-2.0f * (x * y - w * z), 1.0f - 2.0f * (x * x + z * z)) };
        }

        Quaternion slerp(const Quaternion &b, float t) const
        {
                float cosine = dot(b);
                float side = cosine < 0.0f ? -1.0f : 1.0f;
                cosine *= side;
                float mine = 1.0f - t;
                float theirs = t;
                if (cosine < 0.9995f) {
                        float angle = std::acos(cosine);
                        float sine = std::sin(angle);
                        mine = std::sin((1.0f - t) * angle) / sine;
                        theirs = std::sin(t * angle) / sine;
                }
                theirs *= side;
                return Quaternion{ x * mine + b.x * theirs, y * mine + b.y * theirs, z * mine + b.z * theirs, w * mine + b.w * theirs }.normalize();
        }

        bool equals(const Quaternion &b, float tolerance = 1e-6f) const
        {
                return std::fabs(x - b.x) <= tolerance && std::fabs(y - b.y) <= tolerance && std::fabs(z - b.z) <= tolerance && std::fabs(w - b.w) <= tolerance;
        }
};

namespace engine {
        enum class Kind : uint8_t {
                Nil,
                Bool,
                Int,
                Float,
                Text,
                Bytes,
                Array,
                Map,
                Vector,
                Entity,
        };

        class Value;
        using Args = std::vector<Value>;
        using Callable = std::function<Value(const Args &args)>;
        using Off = std::function<bool()>;

        class Value {
        public:
                Kind kind = Kind::Nil;
                bool flag = false;
                int64_t integer = 0;
                double number = 0.0;
                std::string text;
                std::vector<Value> items;
                std::vector<std::pair<Value, Value>> pairs;
                Vector3 vector;
                ::Entity entity;

                Value() = default;
                Value(std::nullptr_t) {}
                Value(bool value) : kind(Kind::Bool), flag(value) {}
                Value(const char *value) : kind(value ? Kind::Text : Kind::Nil), text(value ? value : "") {}
                Value(std::string value) : kind(Kind::Text), text(std::move(value)) {}
                Value(std::string_view value) : kind(Kind::Text), text(value) {}
                Value(Vector3 value) : kind(Kind::Vector), vector(value) {}
                Value(::Entity value) : kind(Kind::Entity), entity(value) {}
                Value(std::vector<Value> values) : kind(Kind::Array), items(std::move(values)) {}

                template<typename T, std::enable_if_t<std::is_integral_v<T> && !std::is_same_v<T, bool>, int> = 0>
                Value(T value) : kind(Kind::Int), integer((int64_t)value) {}

                template<typename T, std::enable_if_t<std::is_floating_point_v<T>, int> = 0>
                Value(T value) : kind(Kind::Float), number((double)value) {}

                template<typename T>
                Value(const std::vector<T> &values) : kind(Kind::Array)
                {
                        for (const T &value : values) {
                                items.emplace_back(value);
                        }
                }

                template<typename T>
                Value(const std::map<std::string, T> &values) : kind(Kind::Map)
                {
                        for (const auto &[key, value] : values) {
                                pairs.emplace_back(Value(key), Value(value));
                        }
                }

                template<typename T>
                Value(const std::optional<T> &value)
                {
                        if (value) {
                                *this = Value(*value);
                        }
                }

                static Value map()
                {
                        Value out;
                        out.kind = Kind::Map;
                        return out;
                }

                static Value array()
                {
                        Value out;
                        out.kind = Kind::Array;
                        return out;
                }

                static Value bytes(std::string_view bytes)
                {
                        Value out;
                        out.kind = Kind::Bytes;
                        out.text.assign(bytes);
                        return out;
                }

                bool isNil() const
                {
                        return kind == Kind::Nil;
                }

                bool isText() const
                {
                        return kind == Kind::Text;
                }

                bool isNumber() const
                {
                        return kind == Kind::Int || kind == Kind::Float;
                }

                bool isMap() const
                {
                        return kind == Kind::Map;
                }

                bool isArray() const
                {
                        return kind == Kind::Array;
                }

                bool asBool(bool otherwise = false) const
                {
                        return kind == Kind::Bool ? flag : kind == Kind::Int ? integer != 0 : otherwise;
                }

                int64_t asInt(int64_t otherwise = 0) const
                {
                        if (kind == Kind::Int) {
                                return integer;
                        }
                        if (kind == Kind::Float && std::isfinite(number) && std::fabs(number) < 9.2e18) {
                                return (int64_t)number;
                        }
                        if (kind == Kind::Bool) {
                                return flag ? 1 : 0;
                        }
                        return otherwise;
                }

                double asFloat(double otherwise = 0.0) const
                {
                        return kind == Kind::Float ? number : kind == Kind::Int ? (double)integer : otherwise;
                }

                const std::string &asText() const
                {
                        static const std::string empty;
                        return kind == Kind::Text || kind == Kind::Bytes ? text : empty;
                }

                std::optional<Vector3> asVector3() const
                {
                        if (kind == Kind::Vector) {
                                return vector;
                        }
                        if (kind == Kind::Array && items.size() >= 3 && items[0].isNumber() && items[1].isNumber() && items[2].isNumber()) {
                                return Vector3{ (float)items[0].asFloat(), (float)items[1].asFloat(), (float)items[2].asFloat() };
                        }
                        return std::nullopt;
                }

                ::Entity asEntity() const
                {
                        return kind == Kind::Entity ? entity : ::Entity{};
                }

                size_t size() const
                {
                        return kind == Kind::Array ? items.size() : kind == Kind::Map ? pairs.size() : 0;
                }

                const Value &operator[](size_t index) const
                {
                        static const Value nil;
                        return kind == Kind::Array && index < items.size() ? items[index] : nil;
                }

                const Value &operator[](std::string_view key) const
                {
                        static const Value nil;
                        for (const auto &[name, value] : pairs) {
                                if (name.kind == Kind::Text && name.text == key) {
                                        return value;
                                }
                        }
                        return nil;
                }

                bool has(std::string_view key) const
                {
                        return std::any_of(pairs.begin(), pairs.end(), [&](const auto &pair) { return pair.first.kind == Kind::Text && pair.first.text == key; });
                }

                Value &set(std::string key, Value value)
                {
                        if (kind != Kind::Map) {
                                *this = map();
                        }
                        for (auto &[name, existing] : pairs) {
                                if (name.kind == Kind::Text && name.text == key) {
                                        existing = std::move(value);
                                        return *this;
                                }
                        }
                        pairs.emplace_back(Value(std::move(key)), std::move(value));
                        return *this;
                }

                Value &push(Value value)
                {
                        if (kind != Kind::Array) {
                                *this = array();
                        }
                        items.push_back(std::move(value));
                        return *this;
                }
        };

        namespace msgpack {
                inline void big(std::string &out, uint64_t value, int size)
                {
                        for (int shift = (size - 1) * 8; shift >= 0; shift -= 8) {
                                out += (char)(value >> shift);
                        }
                }

                inline void sized(std::string &out, uint8_t small, uint8_t b8, uint8_t b16, uint8_t b32, size_t size, size_t smallMost)
                {
                        if (size <= smallMost && small) {
                                out += (char)(small | size);
                        } else if (size <= 0xFF && b8) {
                                out += (char)b8;
                                big(out, size, 1);
                        } else if (size <= 0xFFFF) {
                                out += (char)b16;
                                big(out, size, 2);
                        } else {
                                out += (char)b32;
                                big(out, size, 4);
                        }
                }

                inline void pack(std::string &out, const Value &value, int depth = 0)
                {
                        if (depth > 32) {
                                out += (char)0xC0;
                                return;
                        }
                        switch (value.kind) {
                        case Kind::Nil:
                                out += (char)0xC0;
                                break;
                        case Kind::Bool:
                                out += (char)(value.flag ? 0xC3 : 0xC2);
                                break;
                        case Kind::Int:
                                if (value.integer >= 0 && value.integer <= 0x7F) {
                                        out += (char)value.integer;
                                } else if (value.integer < 0 && value.integer >= -32) {
                                        out += (char)(int8_t)value.integer;
                                } else {
                                        out += (char)0xD3;
                                        big(out, (uint64_t)value.integer, 8);
                                }
                                break;
                        case Kind::Float: {
                                uint64_t bits = 0;
                                memcpy(&bits, &value.number, sizeof bits);
                                out += (char)0xCB;
                                big(out, bits, 8);
                                break;
                        }
                        case Kind::Text:
                                sized(out, 0xA0, 0xD9, 0xDA, 0xDB, value.text.size(), 31);
                                out += value.text;
                                break;
                        case Kind::Bytes:
                                sized(out, 0, 0xC4, 0xC5, 0xC6, value.text.size(), 0);
                                out += value.text;
                                break;
                        case Kind::Array:
                                sized(out, 0x90, 0, 0xDC, 0xDD, value.items.size(), 15);
                                for (const Value &item : value.items) {
                                        pack(out, item, depth + 1);
                                }
                                break;
                        case Kind::Map:
                                sized(out, 0x80, 0, 0xDE, 0xDF, value.pairs.size(), 15);
                                for (const auto &[key, item] : value.pairs) {
                                        pack(out, key, depth + 1);
                                        pack(out, item, depth + 1);
                                }
                                break;
                        case Kind::Vector:
                                out += (char)0xC7;
                                out += (char)12;
                                out += (char)21;
                                out.append((const char *)&value.vector, 12);
                                break;
                        case Kind::Entity:
                                out += (char)0xD8;
                                out += (char)30;
                                out.append((const char *)&value.entity, 16);
                                break;
                        }
                }

                inline std::string packArgs(const Args &args)
                {
                        std::string out;
                        sized(out, 0x90, 0, 0xDC, 0xDD, args.size(), 15);
                        for (const Value &arg : args) {
                                pack(out, arg);
                        }
                        return out;
                }

                struct Reader {
                        std::string_view data;
                        size_t at = 0;
                        bool failed = false;

                        bool has(size_t size)
                        {
                                failed = failed || size > data.size() - at;
                                return !failed;
                        }

                        uint64_t read(int size)
                        {
                                uint64_t value = 0;
                                if (!has((size_t)size)) {
                                        return 0;
                                }
                                for (int i = 0; i < size; i++) {
                                        value = (value << 8) | (uint8_t)data[at++];
                                }
                                return value;
                        }

                        std::string_view take(size_t size)
                        {
                                if (!has(size)) {
                                        return {};
                                }
                                std::string_view out = data.substr(at, size);
                                at += size;
                                return out;
                        }

                        Value extension(int8_t type, std::string_view bytes)
                        {
                                Value out;
                                if (type == 21 && bytes.size() >= 12) {
                                        out.kind = Kind::Vector;
                                        memcpy(&out.vector, bytes.data(), 12);
                                } else if (type == 30 && bytes.size() == 16) {
                                        out.kind = Kind::Entity;
                                        memcpy(&out.entity, bytes.data(), 16);
                                }
                                return out;
                        }

                        Value next(int depth = 0)
                        {
                                if (!has(1) || depth > 32) {
                                        failed = true;
                                        return {};
                                }
                                uint8_t lead = (uint8_t)data[at++];
                                if (lead <= 0x7F) {
                                        return Value((int64_t)lead);
                                }
                                if (lead >= 0xE0) {
                                        return Value((int64_t)(int8_t)lead);
                                }
                                if ((lead & 0xE0) == 0xA0) {
                                        return Value(std::string(take(lead & 0x1F)));
                                }
                                if ((lead & 0xF0) == 0x90) {
                                        return items(lead & 0x0F, depth);
                                }
                                if ((lead & 0xF0) == 0x80) {
                                        return pairs(lead & 0x0F, depth);
                                }
                                switch (lead) {
                                case 0xC0:
                                        return {};
                                case 0xC2:
                                        return Value(false);
                                case 0xC3:
                                        return Value(true);
                                case 0xC4:
                                case 0xC5:
                                case 0xC6:
                                        return Value::bytes(take(read(1 << (lead - 0xC4))));
                                case 0xC7:
                                case 0xC8:
                                case 0xC9: {
                                        size_t size = read(1 << (lead - 0xC7));
                                        int8_t type = (int8_t)read(1);
                                        return extension(type, take(size));
                                }
                                case 0xCA: {
                                        uint32_t bits = (uint32_t)read(4);
                                        float value = 0.0f;
                                        memcpy(&value, &bits, 4);
                                        return Value((double)value);
                                }
                                case 0xCB: {
                                        uint64_t bits = read(8);
                                        double value = 0.0;
                                        memcpy(&value, &bits, 8);
                                        return Value(value);
                                }
                                case 0xCC:
                                case 0xCD:
                                case 0xCE:
                                case 0xCF:
                                        return Value((int64_t)read(1 << (lead - 0xCC)));
                                case 0xD0:
                                        return Value((int64_t)(int8_t)read(1));
                                case 0xD1:
                                        return Value((int64_t)(int16_t)read(2));
                                case 0xD2:
                                        return Value((int64_t)(int32_t)read(4));
                                case 0xD3:
                                        return Value((int64_t)read(8));
                                case 0xD4:
                                case 0xD5:
                                case 0xD6:
                                case 0xD7:
                                case 0xD8: {
                                        int8_t type = (int8_t)read(1);
                                        return extension(type, take((size_t)1 << (lead - 0xD4)));
                                }
                                case 0xD9:
                                case 0xDA:
                                case 0xDB:
                                        return Value(std::string(take(read(1 << (lead - 0xD9)))));
                                case 0xDC:
                                case 0xDD:
                                        return items(read(lead == 0xDC ? 2 : 4), depth);
                                case 0xDE:
                                case 0xDF:
                                        return pairs(read(lead == 0xDE ? 2 : 4), depth);
                                default:
                                        failed = true;
                                        return {};
                                }
                        }

                        Value items(uint64_t count, int depth)
                        {
                                Value out = Value::array();
                                if (count > data.size() - at) {
                                        failed = true;
                                        return out;
                                }
                                for (uint64_t i = 0; i < count && !failed; i++) {
                                        out.items.push_back(next(depth + 1));
                                }
                                return out;
                        }

                        Value pairs(uint64_t count, int depth)
                        {
                                Value out = Value::map();
                                if (count > data.size() - at) {
                                        failed = true;
                                        return out;
                                }
                                for (uint64_t i = 0; i < count && !failed; i++) {
                                        Value key = next(depth + 1);
                                        Value item = next(depth + 1);
                                        out.pairs.emplace_back(std::move(key), std::move(item));
                                }
                                return out;
                        }
                };

                inline std::optional<Value> unpack(std::string_view data)
                {
                        Reader reader{ data };
                        Value out = reader.next();
                        if (reader.failed) {
                                return std::nullopt;
                        }
                        return out;
                }

                inline Args unpackArgs(std::string_view data)
                {
                        std::optional<Value> all = unpack(data);
                        return all && all->isArray() ? std::move(all->items) : Args{};
                }
        }

        template<typename T>
        struct Convert {
                static T from(const Value &value)
                {
                        if constexpr (std::is_same_v<T, bool>) {
                                return value.asBool();
                        } else if constexpr (std::is_integral_v<T>) {
                                return (T)value.asInt();
                        } else if constexpr (std::is_floating_point_v<T>) {
                                return (T)value.asFloat();
                        } else if constexpr (std::is_same_v<T, std::string>) {
                                return value.asText();
                        } else if constexpr (std::is_same_v<T, Vector3>) {
                                return value.asVector3().value_or(Vector3{});
                        } else if constexpr (std::is_same_v<T, ::Entity>) {
                                return value.asEntity();
                        } else if constexpr (std::is_same_v<T, Value>) {
                                return value;
                        } else {
                                static_assert(sizeof(T) == 0, "engine::to can't make this type from a Value");
                        }
                }
        };

        template<typename T>
        struct Convert<std::optional<T>> {
                static std::optional<T> from(const Value &value)
                {
                        return value.isNil() ? std::nullopt : std::optional<T>(Convert<T>::from(value));
                }
        };

        template<typename T>
        struct Convert<std::vector<T>> {
                static std::vector<T> from(const Value &value)
                {
                        std::vector<T> out;
                        for (const Value &item : value.items) {
                                out.push_back(Convert<T>::from(item));
                        }
                        return out;
                }
        };

        template<typename T>
        struct Convert<std::map<std::string, T>> {
                static std::map<std::string, T> from(const Value &value)
                {
                        std::map<std::string, T> out;
                        for (const auto &[key, item] : value.pairs) {
                                out[Convert<std::string>::from(key)] = Convert<T>::from(item);
                        }
                        return out;
                }
        };

        template<typename T>
        T to(const Value &value)
        {
                return Convert<std::decay_t<T>>::from(value);
        }

        template<typename T>
        T argument(const Args &args, size_t index)
        {
                static const Value nil;
                return to<T>(index < args.size() ? args[index] : nil);
        }

        struct Result {
                bool ok = false;
                Value value;
                std::string error;
        };

        struct MousePoint {
                int32_t x = 0;
                int32_t y = 0;
        };

        struct ScriptCall {
                int32_t status = 0;
                std::vector<uint64_t> results;

                bool ok() const
                {
                        return status == 1;
                }
        };

        struct ScriptHookCall {
                int32_t hook = -1;
                std::vector<uint64_t> args;
                std::vector<uint64_t> results;
        };

        struct GameImage {
                uint64_t base = 0;
                uint64_t size = 0;
        };

        struct FunctionResult {
                int32_t status = 0;
                uint64_t value = 0;
                uint64_t xmm = 0;

                bool ok() const
                {
                        return status == 1;
                }

                double asDouble() const
                {
                        double out;
                        memcpy(&out, &xmm, 8);
                        return out;
                }

                float asFloat() const
                {
                        float out;
                        memcpy(&out, &xmm, 4);
                        return out;
                }
        };

        struct TaskEnd {
                int32_t status = -1;
                std::vector<uint8_t> data;

                bool ok() const
                {
                        return status == 5;
                }

                bool cancelled() const
                {
                        return status == 6;
                }

                bool boolean() const
                {
                        return !data.empty() && data[0] != 0;
                }

                int32_t integer() const
                {
                        int32_t value = 0;
                        memcpy(&value, data.data(), data.size() < sizeof value ? data.size() : sizeof value);
                        return value;
                }

                uint64_t wide() const
                {
                        uint64_t value = 0;
                        memcpy(&value, data.data(), data.size() < sizeof value ? data.size() : sizeof value);
                        return value;
                }

                Entity entity() const
                {
                        Entity value;
                        memcpy(value.words, data.data(), data.size() < sizeof value.words ? data.size() : sizeof value.words);
                        return value;
                }
        };

        namespace detail {
                struct Timer {
                        uint64_t at = 0;
                        uint64_t every = 0;
                        std::function<void()> run;
                };

                struct Input {
                        uint8_t held[32] = {};
                        uint8_t pressed[32] = {};
                        uint8_t released[32] = {};
                        int32_t wheel = 0;
                        int32_t movedX = 0;
                        int32_t movedY = 0;
                        int32_t x = 0;
                        int32_t y = 0;
                        uint32_t pointed = 0;
                        uint32_t typedSize = 0;
                        char typed[256] = {};
                };

                static_assert(sizeof(Input) == 380, "the input frame the scripthook gives is 380 bytes");

                struct Listener {
                        std::string name;
                        bool once = false;
                        std::function<void(const Args &args)> run;
                };

                struct State {
                        uint64_t now = 0;
                        uint64_t lastId = 0;
                        std::map<uint64_t, Timer> timers;
                        std::map<uint64_t, std::function<void()>> ticks;
                        std::vector<std::function<void()>> stops;
                        std::map<uint64_t, std::function<void(int)>> keyDowns;
                        std::map<uint64_t, std::function<void(int)>> keyUps;
                        Input input;
                        std::map<uint64_t, Listener> listeners;
                        std::map<std::string, Callable> exports;
                        std::map<int32_t, std::function<void(const TaskEnd &)>> tasks;
                        std::map<int32_t, std::pair<uint32_t, std::function<void(ScriptHookCall &)>>> hooks;
                        std::string invoking;
                };

                inline State &state()
                {
                        static State made;
                        return made;
                }

                inline void write(int32_t level, std::string_view text)
                {
                        __engine_log(level, text.data(), (uint32_t)text.size());
                }

                inline void guarded(const char *what, const std::function<void()> &run)
                {
                        try {
                                run();
                        } catch (const std::exception &error) {
                                write(2, std::string(what) + " threw: " + error.what());
                        } catch (...) {
                                write(2, std::string(what) + " threw something that isn't a std::exception");
                        }
                }

                inline std::string text(std::string_view value)
                {
                        return std::string(value);
                }

                inline std::string text(const std::string &value)
                {
                        return value;
                }

                inline std::string text(const char *value)
                {
                        return value ? std::string(value) : std::string("(null)");
                }

                inline std::string text(bool value)
                {
                        return value ? "true" : "false";
                }

                template<typename T>
                std::string text(T value) requires std::is_arithmetic_v<T>
                {
                        if constexpr (std::is_floating_point_v<T>) {
                                char out[32];
                                snprintf(out, sizeof out, "%.2f", (double)value);
                                return out;
                        } else {
                                return std::to_string(value);
                        }
                }

                inline std::string text(const Entity &value)
                {
                        char out[40];
                        snprintf(out, sizeof out, "%016llx%016llx", (unsigned long long)value.words[1], (unsigned long long)value.words[0]);
                        return out;
                }

                inline std::string text(const Vector3 &value)
                {
                        return text(value.x) + " " + text(value.y) + " " + text(value.z);
                }

                inline std::string text(const Vector2 &value)
                {
                        return text(value.x) + " " + text(value.y);
                }

                inline std::string text(const Quaternion &value)
                {
                        return text(value.x) + " " + text(value.y) + " " + text(value.z) + " " + text(value.w);
                }

                inline std::string text(const Value &value)
                {
                        switch (value.kind) {
                        case Kind::Nil:
                                return "nil";
                        case Kind::Bool:
                                return text(value.flag);
                        case Kind::Int:
                                return text(value.integer);
                        case Kind::Float:
                                return text(value.number);
                        case Kind::Text:
                        case Kind::Bytes:
                                return value.text;
                        case Kind::Vector:
                                return text(value.vector);
                        case Kind::Entity:
                                return text(value.entity);
                        case Kind::Array: {
                                std::string out = "[";
                                for (const Value &item : value.items) {
                                        out += (out.size() > 1 ? ", " : "") + text(item);
                                }
                                return out + "]";
                        }
                        case Kind::Map: {
                                std::string out = "{";
                                for (const auto &[key, item] : value.pairs) {
                                        out += (out.size() > 1 ? ", " : "") + text(key) + ": " + text(item);
                                }
                                return out + "}";
                        }
                        }
                        return "";
                }

                template<typename T>
                struct Traits : Traits<decltype(&std::decay_t<T>::operator())> {
                };

                template<typename C, typename R, typename... A>
                struct Traits<R (C::*)(A...) const> {
                        using Result = R;
                        using Params = std::tuple<std::decay_t<A>...>;
                };

                template<typename C, typename R, typename... A>
                struct Traits<R (C::*)(A...)> {
                        using Result = R;
                        using Params = std::tuple<std::decay_t<A>...>;
                };

                template<typename R, typename... A>
                struct Traits<R (*)(A...)> {
                        using Result = R;
                        using Params = std::tuple<std::decay_t<A>...>;
                };

                template<typename F, typename Params, size_t... I>
                decltype(auto) applyFrom(F &function, const Args &args, std::index_sequence<I...>)
                {
                        return function(argument<std::tuple_element_t<I, Params>>(args, I)...);
                }

                template<typename F>
                decltype(auto) apply(F &function, const Args &args)
                {
                        using Params = typename Traits<F>::Params;
                        if constexpr (std::tuple_size_v<Params> == 1) {
                                if constexpr (std::is_same_v<std::tuple_element_t<0, Params>, Args>) {
                                        return function(args);
                                } else {
                                        return applyFrom<F, Params>(function, args, std::make_index_sequence<1>());
                                }
                        } else {
                                return applyFrom<F, Params>(function, args, std::make_index_sequence<std::tuple_size_v<Params>>());
                        }
                }

                inline std::string received(const std::string &record, size_t &at)
                {
                        uint32_t size = 0;
                        if (record.size() - at < 4) {
                                at = record.size();
                                return "";
                        }
                        memcpy(&size, record.data() + at, 4);
                        at += 4;
                        size = (uint32_t)std::min<size_t>(size, record.size() - at);
                        std::string out = record.substr(at, size);
                        at += size;
                        return out;
                }

                inline std::string pulled(int32_t (*pull)(char *out, uint32_t room))
                {
                        std::string record(512, '\0');
                        int32_t size = pull(record.data(), (uint32_t)record.size());
                        if (size > (int32_t)record.size()) {
                                record.resize((size_t)size);
                                size = pull(record.data(), (uint32_t)record.size());
                        }
                        record.resize(size > 0 ? (size_t)size : 0);
                        return record;
                }

                inline void events()
                {
                        State &s = state();
                        for (std::string record = pulled(__engine_next_event); !record.empty(); record = pulled(__engine_next_event)) {
                                size_t at = 0;
                                std::string from = received(record, at);
                                std::string name = received(record, at);
                                Args args = msgpack::unpackArgs(std::string_view(record).substr(at));
                                std::vector<uint64_t> heard;
                                for (const auto &[id, listener] : s.listeners) {
                                        if (listener.name == name) {
                                                heard.push_back(id);
                                        }
                                }
                                for (uint64_t id : heard) {
                                        auto found = s.listeners.find(id);
                                        if (found == s.listeners.end()) {
                                                continue;
                                        }
                                        std::function<void(const Args &)> run = found->second.run;
                                        if (found->second.once) {
                                                s.listeners.erase(found);
                                        }
                                        s.invoking = from;
                                        guarded(("The " + name + " handler").c_str(), [&] { run(args); });
                                }
                                s.invoking.clear();
                        }
                }

                inline void answer()
                {
                        State &s = state();
                        std::string record = pulled(__engine_export_args);
                        size_t at = 0;
                        std::string caller = received(record, at);
                        std::string name = received(record, at);
                        Args args = msgpack::unpackArgs(std::string_view(record).substr(at));
                        auto found = s.exports.find(name);
                        std::string reply;
                        bool ok = false;
                        if (found == s.exports.end()) {
                                msgpack::pack(reply, Value("there is no export named " + name));
                        } else {
                                std::string outer = std::move(s.invoking);
                                s.invoking = caller;
                                try {
                                        msgpack::pack(reply, found->second(args));
                                        ok = true;
                                } catch (const std::exception &error) {
                                        msgpack::pack(reply, Value(std::string("the export threw: ") + error.what()));
                                } catch (...) {
                                        msgpack::pack(reply, Value("the export threw something that isn't a std::exception"));
                                }
                                s.invoking = std::move(outer);
                        }
                        __engine_export_return(ok, reply.data(), (uint32_t)reply.size());
                }

                template<typename... T>
                std::string joined(const T &...values)
                {
                        std::string out;
                        ((out += (out.empty() ? "" : " ") + text(values)), ...);
                        return out;
                }

                struct Call {
                        uint64_t args[32];
                        uint32_t count = 0;
                        uint32_t outs = 0;
                        void *outTo[32];
                        uint8_t outKind[32];
                        uint32_t outCount = 0;
                        Vector3 *vectorTo[8];
                        alignas(16) Any vectorCells[8][2];
                        uint32_t vectorCount = 0;
                        alignas(16) uint64_t results[4 + 2 * 32];

                        void put(int value)
                        {
                                args[count++] = (uint32_t)value;
                        }

                        void put(Any value)
                        {
                                args[count++] = value;
                        }

                        void put(bool value)
                        {
                                args[count++] = value ? 1 : 0;
                        }

                        void put(float value)
                        {
                                uint32_t bits;
                                memcpy(&bits, &value, sizeof bits);
                                args[count++] = bits;
                        }

                        void put(const Entity &value)
                        {
                                args[count++] = value.words[0];
                                args[count++] = value.words[1];
                        }

                        void put(const Vector3 &value)
                        {
                                uint32_t bits[3];
                                memcpy(bits, &value, sizeof bits);
                                args[count++] = (uint64_t)bits[0] | (uint64_t)bits[1] << 32;
                                args[count++] = bits[2];
                        }

                        void put(const char *value)
                        {
                                std::string_view given = value ? value : "";
                                __engine_native_text(count, given.data(), (uint32_t)given.size());
                                args[count++] = 0;
                        }

                        void ref(Any *cells, uint32_t length)
                        {
                                __engine_native_ref(count, cells, length * 8);
                                args[count++] = 0;
                        }

                        void ref(Vector3 *value)
                        {
                                Any *cells = vectorCells[vectorCount];
                                vectorTo[vectorCount++] = value;
                                cells[0] = 0;
                                cells[1] = 0;
                                if (value) {
                                        memcpy(cells, value, sizeof(Vector3));
                                }
                                ref(cells, 2);
                        }

                        template<typename T>
                        void out(T *to)
                        {
                                outs |= 1u << count;
                                outTo[outCount] = to;
                                outKind[outCount++] = std::is_same_v<T, int> ? 0 : std::is_same_v<T, float> ? 1 : std::is_same_v<T, bool> ? 2 : std::is_same_v<T, Vector3> ? 3 : std::is_same_v<T, Entity> ? 4 : 5;
                                uint64_t initial = 0;
                                if constexpr (std::is_same_v<T, int> || std::is_same_v<T, float> || std::is_same_v<T, Any>) {
                                        if (to) {
                                                memcpy(&initial, to, sizeof(T));
                                        }
                                }
                                args[count++] = initial;
                        }

                        void run(uint64_t hash)
                        {
                                __engine_native(hash, args, count, outs, results, 4 + 2 * outCount);
                                for (uint32_t k = 0; k < vectorCount; k++) {
                                        if (vectorTo[k]) {
                                                memcpy(vectorTo[k], vectorCells[k], sizeof(Vector3));
                                        }
                                }
                                for (uint32_t k = 0; k < outCount; k++) {
                                        const uint64_t *at = results + 4 + 2 * k;
                                        void *to = outTo[k];
                                        if (!to) {
                                                continue;
                                        }
                                        switch (outKind[k]) {
                                        case 0:
                                                *(int *)to = (int)(uint32_t)at[0];
                                                break;
                                        case 1:
                                                memcpy(to, at, sizeof(float));
                                                break;
                                        case 2:
                                                *(bool *)to = (uint32_t)at[0] != 0;
                                                break;
                                        case 3:
                                                memcpy(to, at, sizeof(Vector3));
                                                break;
                                        case 4:
                                                memcpy(to, at, sizeof(Entity));
                                                break;
                                        default:
                                                *(Any *)to = at[0];
                                                break;
                                        }
                                }
                        }

                        void none(uint64_t hash)
                        {
                                run(hash);
                        }

                        int integer(uint64_t hash)
                        {
                                run(hash);
                                return (int)(uint32_t)results[0];
                        }

                        bool boolean(uint64_t hash)
                        {
                                run(hash);
                                return (uint8_t)results[0] != 0;
                        }

                        float number(uint64_t hash)
                        {
                                run(hash);
                                float value;
                                memcpy(&value, results, sizeof value);
                                return value;
                        }

                        Entity entity(uint64_t hash)
                        {
                                run(hash);
                                return Entity{ { results[0], results[1] } };
                        }

                        Vector3 vector(uint64_t hash)
                        {
                                run(hash);
                                Vector3 value;
                                memcpy(&value, results, sizeof value);
                                return value;
                        }
                };

                inline void tick(uint64_t now)
                {
                        State &s = state();
                        s.now = now;
                        events();
                        __engine_input(&s.input, sizeof s.input);
                        std::vector<std::pair<int, bool>> changes;
                        for (int vk = 1; vk < 256; vk++) {
                                if (s.input.pressed[vk >> 3] >> (vk & 7) & 1) {
                                        changes.emplace_back(vk, true);
                                }
                                if (s.input.released[vk >> 3] >> (vk & 7) & 1) {
                                        changes.emplace_back(vk, false);
                                }
                        }
                        for (const auto &[vk, down] : changes) {
                                std::vector<std::function<void(int)>> runs;
                                for (const auto &[id, run] : down ? s.keyDowns : s.keyUps) {
                                        runs.push_back(run);
                                }
                                for (const auto &run : runs) {
                                        guarded(down ? "An onKeyDown handler" : "An onKeyUp handler", [&] { run(vk); });
                                }
                        }
                        std::vector<std::function<void()>> ticks;
                        for (const auto &[id, run] : s.ticks) {
                                ticks.push_back(run);
                        }
                        for (const auto &run : ticks) {
                                guarded("An onTick handler", run);
                        }
                        std::vector<std::pair<std::function<void(const TaskEnd &)>, TaskEnd>> ended;
                        for (auto task = s.tasks.begin(); task != s.tasks.end();) {
                                TaskEnd end;
                                end.status = __engine_task_status(task->first);
                                if (end.status >= 0 && end.status < 5) {
                                        ++task;
                                        continue;
                                }
                                if (end.status == 5) {
                                        uint8_t data[256];
                                        int32_t size = __engine_task_result(task->first, data, sizeof data);
                                        end.data.assign(data, data + (size > 0 && size <= (int32_t)sizeof data ? size : 0));
                                        end.status = size >= 0 ? 5 : -1;
                                }
                                __engine_task_free(task->first);
                                ended.emplace_back(std::move(task->second), std::move(end));
                                task = s.tasks.erase(task);
                        }
                        for (const auto &[run, end] : ended) {
                                guarded("An onTaskEnd handler", [&] { run(end); });
                        }
                        std::vector<uint64_t> due;
                        for (const auto &[id, timer] : s.timers) {
                                if (timer.at <= now) {
                                        due.push_back(id);
                                }
                        }
                        for (uint64_t id : due) {
                                auto found = s.timers.find(id);
                                if (found == s.timers.end()) {
                                        continue;
                                }
                                std::function<void()> run = found->second.run;
                                if (found->second.every) {
                                        found->second.at = now + found->second.every;
                                } else {
                                        s.timers.erase(found);
                                }
                                guarded("A timer", run);
                        }
                }
        }

        template<typename... T>
        void log(const T &...values)
        {
                detail::write(0, detail::joined(values...));
        }

        template<typename... T>
        void warn(const T &...values)
        {
                detail::write(1, detail::joined(values...));
        }

        template<typename... T>
        void error(const T &...values)
        {
                detail::write(2, detail::joined(values...));
        }

        inline void notify(std::string_view text)
        {
                __engine_notify(text.data(), (uint32_t)text.size());
        }

        inline uint64_t nowMs()
        {
                return (uint64_t)__engine_now();
        }

        inline uint64_t setTimeout(uint64_t ms, std::function<void()> run)
        {
                detail::State &s = detail::state();
                uint64_t id = ++s.lastId;
                s.timers[id] = detail::Timer{ s.now + ms, 0, std::move(run) };
                return id;
        }

        inline uint64_t setInterval(uint64_t ms, std::function<void()> run)
        {
                detail::State &s = detail::state();
                uint64_t id = ++s.lastId;
                s.timers[id] = detail::Timer{ s.now + (ms ? ms : 1), ms ? ms : 1, std::move(run) };
                return id;
        }

        inline bool clearTimer(uint64_t id)
        {
                return detail::state().timers.erase(id) > 0;
        }

        inline uint64_t onTick(std::function<void()> run)
        {
                detail::State &s = detail::state();
                uint64_t id = ++s.lastId;
                s.ticks[id] = std::move(run);
                return id;
        }

        inline bool offTick(uint64_t id)
        {
                return detail::state().ticks.erase(id) > 0;
        }

        inline bool onTaskEnd(int32_t task, std::function<void(const TaskEnd &)> run)
        {
                if (task <= 0) {
                        return false;
                }
                detail::state().tasks[task] = std::move(run);
                return true;
        }

        inline bool cancelTask(int32_t task)
        {
                return __engine_task_cancel(task) != 0;
        }

        inline uint32_t joaat(std::string_view text)
        {
                uint32_t hash = 0;
                for (char c : text) {
                        hash += (uint8_t)(c >= 'A' && c <= 'Z' ? c + 32 : c);
                        hash += hash << 10;
                        hash ^= hash >> 6;
                }
                hash += hash << 3;
                hash ^= hash >> 11;
                hash += hash << 15;
                return hash;
        }

        template<typename T>
        std::optional<T> getGlobal(std::string_view script, uint32_t offset)
        {
                static_assert(std::is_trivially_copyable_v<T> && sizeof(T) <= 16, "a global is up to 16 bytes of plain data");
                T value;
                if (!__engine_global(joaat(script), offset, &value, sizeof(T), 0)) {
                        return std::nullopt;
                }
                return value;
        }

        template<typename T>
        bool setGlobal(std::string_view script, uint32_t offset, const T &value)
        {
                static_assert(std::is_trivially_copyable_v<T> && sizeof(T) <= 16, "a global is up to 16 bytes of plain data");
                return __engine_global(joaat(script), offset, (void *)&value, sizeof(T), 1) != 0;
        }

        inline ScriptCall callScriptFunction(std::string_view script, uint32_t offset, std::initializer_list<uint64_t> args = {}, uint32_t results = 0)
        {
                ScriptCall call;
                std::vector<uint64_t> cells(args);
                call.results.resize(results);
                call.status = __engine_script_call(joaat(script), offset, cells.data(), (uint32_t)(cells.size() * 8), call.results.data(), results * 8);
                return call;
        }

        inline int32_t hookScriptFunction(std::string_view script, uint32_t offset, uint32_t results, std::function<void(ScriptHookCall &)> run)
        {
                int32_t hook = __engine_script_hook(joaat(script), offset, results);
                if (hook >= 0) {
                        detail::state().hooks[hook] = { results, std::move(run) };
                }
                return hook;
        }

        inline int32_t hookScriptFunctionBefore(std::string_view script, uint32_t offset, std::function<void(ScriptHookCall &)> run)
        {
                int32_t hook = __engine_script_hook_before(joaat(script), offset);
                if (hook >= 0) {
                        detail::state().hooks[hook] = { UINT32_MAX, std::move(run) };
                }
                return hook;
        }

        inline bool unhookScriptFunction(int32_t hook)
        {
                detail::state().hooks.erase(hook);
                return __engine_script_unhook(hook) != 0;
        }

        namespace detail {
                inline void hooked(int32_t hook)
                {
                        auto found = state().hooks.find(hook);
                        if (found == state().hooks.end()) {
                                return;
                        }
                        ScriptHookCall call;
                        call.hook = hook;
                        call.args.resize(256);
                        int32_t bytes = __engine_hook_args(call.args.data(), (uint32_t)(call.args.size() * 8));
                        call.args.resize(bytes > 0 ? (size_t)bytes / 8 : 0);
                        bool before = found->second.first == UINT32_MAX;
                        call.results.resize(before ? 0 : found->second.first);
                        std::function<void(ScriptHookCall &)> run = found->second.second;
                        guarded("A script hook", [&] { run(call); });
                        const std::vector<uint64_t> &answer = before ? call.args : call.results;
                        __engine_hook_return(answer.data(), (uint32_t)(answer.size() * 8));
                }
        }

        inline GameImage gameImage()
        {
                GameImage image;
                __engine_game_image(&image, sizeof image);
                return image;
        }

        inline std::vector<uint8_t> readBytes(uint64_t address, uint32_t size)
        {
                std::vector<uint8_t> bytes(size);
                if (__engine_memory_read(address, bytes.data(), size) != (int32_t)size) {
                        bytes.clear();
                }
                return bytes;
        }

        template<typename T>
        std::optional<T> readMemory(uint64_t address)
        {
                static_assert(std::is_trivially_copyable_v<T>, "game memory is read as plain data");
                T value;
                if (__engine_memory_read(address, &value, sizeof(T)) != (int32_t)sizeof(T)) {
                        return std::nullopt;
                }
                return value;
        }

        inline bool writeBytes(uint64_t address, const std::vector<uint8_t> &bytes)
        {
                return __engine_memory_write(address, bytes.data(), (uint32_t)bytes.size()) == (int32_t)bytes.size();
        }

        template<typename T>
        bool writeMemory(uint64_t address, const T &value)
        {
                static_assert(std::is_trivially_copyable_v<T>, "game memory is written as plain data");
                return __engine_memory_write(address, &value, sizeof(T)) == (int32_t)sizeof(T);
        }

        inline uint64_t findPattern(std::string_view pattern, uint32_t index = 0, uint64_t from = 0, uint64_t size = 0)
        {
                return __engine_memory_find(pattern.data(), (uint32_t)pattern.size(), index, from, size);
        }

        inline uint64_t resolveRelative(uint64_t address, uint32_t offset, uint32_t length)
        {
                std::optional<int32_t> relative = readMemory<int32_t>(address + offset);
                return relative ? address + length + (int64_t)*relative : 0;
        }

        template<typename... A>
        FunctionResult callFunction(uint64_t address, A... args)
        {
                static_assert(sizeof...(A) <= 16, "a game function is called with at most 16 arguments");
                uint64_t cells[sizeof...(A) + 1] = {};
                uint32_t mask = 0;
                uint32_t index = 0;
                auto pack = [&](auto value) {
                        using V = decltype(value);
                        uint64_t cell = 0;
                        if constexpr (std::is_same_v<V, float>) {
                                memcpy(&cell, &value, 4);
                                mask |= index < 4 ? 1u << index : 0;
                        } else if constexpr (std::is_same_v<V, double>) {
                                memcpy(&cell, &value, 8);
                                mask |= index < 4 ? 1u << index : 0;
                        } else {
                                static_assert(std::is_integral_v<V> || std::is_enum_v<V>, "a game function takes numbers, floats and game addresses as uint64_t");
                                cell = (uint64_t)(int64_t)value;
                        }
                        cells[index++] = cell;
                };
                (pack(args), ...);
                FunctionResult result;
                uint64_t out[2] = { 0, 0 };
                result.status = __engine_function_call(address, cells, index, mask, out, sizeof out);
                result.value = out[0];
                result.xmm = out[1];
                return result;
        }

        inline bool isKeyDown(int vk)
        {
                return vk > 0 && vk < 256 && (detail::state().input.held[vk >> 3] >> (vk & 7) & 1);
        }

        inline bool isKeyJustPressed(int vk)
        {
                return vk > 0 && vk < 256 && (detail::state().input.pressed[vk >> 3] >> (vk & 7) & 1);
        }

        inline bool isKeyJustReleased(int vk)
        {
                return vk > 0 && vk < 256 && (detail::state().input.released[vk >> 3] >> (vk & 7) & 1);
        }

        inline float mouseWheel()
        {
                return (float)detail::state().input.wheel / 120.0f;
        }

        inline MousePoint mouseMoved()
        {
                return MousePoint{ detail::state().input.movedX, detail::state().input.movedY };
        }

        inline std::optional<MousePoint> mousePosition()
        {
                const detail::Input &input = detail::state().input;
                return input.pointed ? std::optional<MousePoint>(MousePoint{ input.x, input.y }) : std::nullopt;
        }

        inline std::string typedText()
        {
                const detail::Input &input = detail::state().input;
                return std::string(input.typed, input.typedSize <= sizeof input.typed ? input.typedSize : 0);
        }

        inline Off onKeyDown(std::function<void(int)> run)
        {
                detail::State &s = detail::state();
                uint64_t id = ++s.lastId;
                s.keyDowns[id] = std::move(run);
                return [id] { return detail::state().keyDowns.erase(id) > 0; };
        }

        inline Off onKeyUp(std::function<void(int)> run)
        {
                detail::State &s = detail::state();
                uint64_t id = ++s.lastId;
                s.keyUps[id] = std::move(run);
                return [id] { return detail::state().keyUps.erase(id) > 0; };
        }

        inline void onStop(std::function<void()> run)
        {
                detail::state().stops.push_back(std::move(run));
        }

        template<typename F>
        Off on(std::string name, F handler)
        {
                detail::State &s = detail::state();
                uint64_t id = ++s.lastId;
                s.listeners[id] = detail::Listener{ std::move(name), false, [handler](const Args &args) mutable { detail::apply(handler, args); } };
                return [id] { return detail::state().listeners.erase(id) > 0; };
        }

        template<typename F>
        Off once(std::string name, F handler)
        {
                detail::State &s = detail::state();
                uint64_t id = ++s.lastId;
                s.listeners[id] = detail::Listener{ std::move(name), true, [handler](const Args &args) mutable { detail::apply(handler, args); } };
                return [id] { return detail::state().listeners.erase(id) > 0; };
        }

        template<typename... T>
        bool emitTo(std::string_view resource, std::string_view name, T &&...args)
        {
                std::string data = msgpack::packArgs(Args{ Value(std::forward<T>(args))... });
                return __engine_emit(resource.data(), (uint32_t)resource.size(), name.data(), (uint32_t)name.size(), data.data(), (uint32_t)data.size()) != 0;
        }

        template<typename... T>
        bool emit(std::string_view name, T &&...args)
        {
                return emitTo("", name, std::forward<T>(args)...);
        }

        template<typename F>
        void addExport(std::string name, F function)
        {
                detail::state().exports[std::move(name)] = [function](const Args &args) mutable -> Value {
                        if constexpr (std::is_void_v<typename detail::Traits<F>::Result>) {
                                detail::apply(function, args);
                                return Value();
                        } else {
                                return Value(detail::apply(function, args));
                        }
                };
        }

        template<typename... T>
        Result callExport(std::string_view resource, std::string_view name, T &&...args)
        {
                std::string data = msgpack::packArgs(Args{ Value(std::forward<T>(args))... });
                int32_t status = __engine_export_call(resource.data(), (uint32_t)resource.size(), name.data(), (uint32_t)name.size(), data.data(), (uint32_t)data.size());
                Value value = msgpack::unpack(detail::pulled(__engine_export_result)).value_or(Value());
                return status == 1 ? Result{ true, std::move(value), "" } : Result{ false, Value(), value.asText() };
        }

        namespace math {
                inline float clamp(float value, float least, float most)
                {
                        return std::fmin(std::fmax(value, least), most);
                }

                inline float lerp(float from, float to, float t)
                {
                        return from + (to - from) * t;
                }

                inline float toRadians(float degrees)
                {
                        return degrees * 3.14159265f / 180.0f;
                }

                inline float toDegrees(float radians)
                {
                        return radians * 180.0f / 3.14159265f;
                }

                inline float wrapAngle(float angle)
                {
                        float turned = std::fmod(angle, 6.2831853f);
                        return turned > 3.14159265f ? turned - 6.2831853f : turned <= -3.14159265f ? turned + 6.2831853f : turned;
                }

                inline float angleDifference(float from, float to)
                {
                        return wrapAngle(to - from);
                }

                inline float moveTowards(float from, float to, float step)
                {
                        return std::fabs(to - from) <= step ? to : from + (to > from ? step : -step);
                }

                inline Vector3 toWorld(const Vector3 &position, const Quaternion &rotation, const Vector3 &offset)
                {
                        return position.add(rotation.rotate(offset));
                }

                inline Vector3 toWorld(const Vector3 &position, float heading, const Vector3 &offset)
                {
                        return toWorld(position, Quaternion::fromHeading(heading), offset);
                }

                inline Vector3 toLocal(const Vector3 &position, const Quaternion &rotation, const Vector3 &point)
                {
                        return rotation.conjugate().rotate(point.sub(position));
                }

                inline Vector3 toLocal(const Vector3 &position, float heading, const Vector3 &point)
                {
                        return toLocal(position, Quaternion::fromHeading(heading), point);
                }
        }

        namespace storage {
                inline std::optional<std::string> get(std::string_view key)
                {
                        std::string value(256, '\0');
                        int32_t size = __engine_storage_get(key.data(), (uint32_t)key.size(), value.data(), (uint32_t)value.size());
                        if (size > (int32_t)value.size()) {
                                value.resize((size_t)size);
                                size = __engine_storage_get(key.data(), (uint32_t)key.size(), value.data(), (uint32_t)value.size());
                        }
                        if (size < 0) {
                                return std::nullopt;
                        }
                        value.resize((size_t)size);
                        return value;
                }

                inline bool set(std::string_view key, std::string_view value)
                {
                        return __engine_storage_set(key.data(), (uint32_t)key.size(), value.data(), (uint32_t)value.size()) == 1;
                }

                inline bool remove(std::string_view key)
                {
                        return __engine_storage_remove(key.data(), (uint32_t)key.size()) != 0;
                }

                inline void clear()
                {
                        __engine_storage_clear();
                }

                inline uint32_t count()
                {
                        return (uint32_t)__engine_storage_count();
                }

                inline std::optional<std::string> key(uint32_t index)
                {
                        std::string name(256, '\0');
                        int32_t size = __engine_storage_key(index, name.data(), (uint32_t)name.size());
                        if (size > (int32_t)name.size()) {
                                name.resize((size_t)size);
                                size = __engine_storage_key(index, name.data(), (uint32_t)name.size());
                        }
                        if (size < 0) {
                                return std::nullopt;
                        }
                        name.resize((size_t)size);
                        return name;
                }
        }

        inline std::string getCurrentResourceName()
        {
                char name[128];
                int32_t size = __engine_resource_name(name, sizeof name);
                return std::string(name, size > 0 && size <= (int32_t)sizeof name ? (size_t)size : 0);
        }

        inline std::optional<std::string> getResourceMetadata(std::string_view resource, std::string_view key)
        {
                std::string value(1024, '\0');
                int32_t size = __engine_metadata(resource.data(), (uint32_t)resource.size(), key.data(), (uint32_t)key.size(), value.data(), (uint32_t)value.size());
                if (size < 0) {
                        return std::nullopt;
                }
                value.resize((size_t)size);
                return value;
        }

        inline const std::string &getInvokingResource()
        {
                return detail::state().invoking;
        }
}

#include "ext/natives/natives.h"

#define Resource \
        static void engine_resource(); \
        extern "C" __attribute__((export_name("__engine_start"))) void __engine_start() { std::setvbuf(stdout, nullptr, _IOLBF, 0); engine::detail::state().now = engine::nowMs(); __engine_input(&engine::detail::state().input, sizeof engine::detail::state().input); engine::detail::guarded("The resource's start", engine_resource); } \
        extern "C" __attribute__((export_name("__engine_tick"))) void __engine_tick(int64_t now) { engine::detail::tick((uint64_t)now); } \
        extern "C" __attribute__((export_name("__engine_export"))) void __engine_export() { engine::detail::answer(); } \
        extern "C" __attribute__((export_name("__engine_hook"))) void __engine_hook(int32_t hook) { engine::detail::hooked(hook); } \
        extern "C" __attribute__((export_name("__engine_stop"))) void __engine_stop() { for (const std::function<void()> &run : engine::detail::state().stops) { engine::detail::guarded("An onStop handler", run); } } \
        static void engine_resource()
