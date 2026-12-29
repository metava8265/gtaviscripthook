global using Any = System.UInt64;

using System;
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text;

public struct Entity : IEquatable<Entity> {
        public ulong Low;
        public ulong High;

        public Entity(ulong low, ulong high)
        {
                Low = low;
                High = high;
        }

        public bool Exists => Low != 0 || High != 0;

        public bool Equals(Entity other) => Low == other.Low && High == other.High;

        public override bool Equals(object other) => other is Entity entity && Equals(entity);

        public override int GetHashCode() => HashCode.Combine(Low, High);

        public static bool operator ==(Entity a, Entity b) => a.Equals(b);

        public static bool operator !=(Entity a, Entity b) => !a.Equals(b);

        public static implicit operator bool(Entity entity) => entity.Exists;

        public override string ToString() => High.ToString("x16") + Low.ToString("x16");
}

public struct Vector2 {
        public float X;
        public float Y;

        public Vector2(float x, float y)
        {
                X = x;
                Y = y;
        }

        public static Vector2 FromHeading(float heading) => new Vector2(-MathF.Sin(heading), MathF.Cos(heading));

        public Vector2 Add(Vector2 b) => new Vector2(X + b.X, Y + b.Y);

        public Vector2 Sub(Vector2 b) => new Vector2(X - b.X, Y - b.Y);

        public Vector2 Scale(float by) => new Vector2(X * by, Y * by);

        public Vector2 Neg() => new Vector2(-X, -Y);

        public float Dot(Vector2 b) => X * b.X + Y * b.Y;

        public float LengthSquared() => X * X + Y * Y;

        public float Length() => MathF.Sqrt(LengthSquared());

        public float Distance(Vector2 b) => Sub(b).Length();

        public Vector2 Normalize()
        {
                float size = Length();
                return size > 0 ? Scale(1 / size) : new Vector2(0, 0);
        }

        public Vector2 Lerp(Vector2 b, float t) => new Vector2(X + (b.X - X) * t, Y + (b.Y - Y) * t);

        public bool Equals(Vector2 b, float tolerance = 1e-6f) => MathF.Abs(X - b.X) <= tolerance && MathF.Abs(Y - b.Y) <= tolerance;

        public float Heading()
        {
                float angle = MathF.Atan2(-X, Y);
                return angle < 0 ? angle + 2 * MathF.PI : angle;
        }

        public override string ToString() => Engine.Text(X) + " " + Engine.Text(Y);
}

public struct Vector3 {
        public float X;
        public float Y;
        public float Z;

        public Vector3(float x, float y, float z)
        {
                X = x;
                Y = y;
                Z = z;
        }

        public static Vector3 Zero => new Vector3(0, 0, 0);

        public static Vector3 Right => new Vector3(1, 0, 0);

        public static Vector3 Forward => new Vector3(0, 1, 0);

        public static Vector3 Up => new Vector3(0, 0, 1);

        public static Vector3 FromHeading(float heading, float pitch = 0)
        {
                float flat = MathF.Cos(pitch);
                return new Vector3(-MathF.Sin(heading) * flat, MathF.Cos(heading) * flat, MathF.Sin(pitch));
        }

        public Vector3 Add(Vector3 b) => new Vector3(X + b.X, Y + b.Y, Z + b.Z);

        public Vector3 Sub(Vector3 b) => new Vector3(X - b.X, Y - b.Y, Z - b.Z);

        public Vector3 Scale(float by) => new Vector3(X * by, Y * by, Z * by);

        public Vector3 Neg() => new Vector3(-X, -Y, -Z);

        public float Dot(Vector3 b) => X * b.X + Y * b.Y + Z * b.Z;

        public Vector3 Cross(Vector3 b) => new Vector3(Y * b.Z - Z * b.Y, Z * b.X - X * b.Z, X * b.Y - Y * b.X);

        public float LengthSquared() => X * X + Y * Y + Z * Z;

        public float Length() => MathF.Sqrt(LengthSquared());

        public float DistanceSquared(Vector3 b) => Sub(b).LengthSquared();

        public float Distance(Vector3 b) => MathF.Sqrt(DistanceSquared(b));

        public float Distance2d(Vector3 b) => MathF.Sqrt((X - b.X) * (X - b.X) + (Y - b.Y) * (Y - b.Y));

        public Vector3 Normalize()
        {
                float size = Length();
                return size > 0 ? Scale(1 / size) : Zero;
        }

        public Vector3 Lerp(Vector3 b, float t) => new Vector3(X + (b.X - X) * t, Y + (b.Y - Y) * t, Z + (b.Z - Z) * t);

        public bool Equals(Vector3 b, float tolerance = 1e-6f) => MathF.Abs(X - b.X) <= tolerance && MathF.Abs(Y - b.Y) <= tolerance && MathF.Abs(Z - b.Z) <= tolerance;

        public float AngleTo(Vector3 b)
        {
                float lengths = MathF.Sqrt(LengthSquared() * b.LengthSquared());
                return lengths > 0 ? MathF.Acos(MathF.Min(1, MathF.Max(-1, Dot(b) / lengths))) : 0;
        }

        public float Heading() => new Vector2(X, Y).Heading();

        public override string ToString() => Engine.Text(X) + " " + Engine.Text(Y) + " " + Engine.Text(Z);
}

public struct Quaternion {
        public float X;
        public float Y;
        public float Z;
        public float W;

        public Quaternion(float x, float y, float z, float w)
        {
                X = x;
                Y = y;
                Z = z;
                W = w;
        }

        public static Quaternion Identity => new Quaternion(0, 0, 0, 1);

        public static Quaternion FromAxisAngle(Vector3 axis, float angle)
        {
                Vector3 unit = axis.Normalize();
                float sine = MathF.Sin(angle / 2);
                return new Quaternion(unit.X * sine, unit.Y * sine, unit.Z * sine, MathF.Cos(angle / 2));
        }

        public static Quaternion FromHeading(float heading) => new Quaternion(0, 0, MathF.Sin(heading / 2), MathF.Cos(heading / 2));

        public static Quaternion FromEuler(Vector3 rotation)
        {
                float sx = MathF.Sin(rotation.X / 2);
                float cx = MathF.Cos(rotation.X / 2);
                float sy = MathF.Sin(rotation.Y / 2);
                float cy = MathF.Cos(rotation.Y / 2);
                float sz = MathF.Sin(rotation.Z / 2);
                float cz = MathF.Cos(rotation.Z / 2);
                return new Quaternion(cz * sx * cy - sz * cx * sy, cz * cx * sy + sz * sx * cy, cz * sx * sy + sz * cx * cy, cz * cx * cy - sz * sx * sy);
        }

        public static Quaternion FromTo(Vector3 from, Vector3 to)
        {
                Vector3 a = from.Normalize();
                Vector3 b = to.Normalize();
                float cosine = a.Dot(b);
                if (cosine < -0.999999f) {
                        return FromAxisAngle(MathF.Abs(a.X) < 0.9f ? a.Cross(Vector3.Right) : a.Cross(Vector3.Forward), MathF.PI);
                }
                Vector3 axis = a.Cross(b);
                return new Quaternion(axis.X, axis.Y, axis.Z, 1 + cosine).Normalize();
        }

        public static Quaternion LookAt(Vector3 direction) => LookAt(direction, Vector3.Up);

        public static Quaternion LookAt(Vector3 direction, Vector3 upward)
        {
                Vector3 forward = direction.Normalize();
                Vector3 right = forward.Cross(upward).Normalize();
                if (right.LengthSquared() == 0) {
                        return FromTo(Vector3.Forward, forward);
                }
                Vector3 above = right.Cross(forward);
                float trace = right.X + forward.Y + above.Z;
                if (trace > 0) {
                        float s = 2 * MathF.Sqrt(trace + 1);
                        return new Quaternion((forward.Z - above.Y) / s, (above.X - right.Z) / s, (right.Y - forward.X) / s, s / 4);
                }
                if (right.X > forward.Y && right.X > above.Z) {
                        float s = 2 * MathF.Sqrt(1 + right.X - forward.Y - above.Z);
                        return new Quaternion(s / 4, (forward.X + right.Y) / s, (above.X + right.Z) / s, (forward.Z - above.Y) / s);
                }
                if (forward.Y > above.Z) {
                        float s = 2 * MathF.Sqrt(1 + forward.Y - right.X - above.Z);
                        return new Quaternion((forward.X + right.Y) / s, s / 4, (above.Y + forward.Z) / s, (above.X - right.Z) / s);
                }
                float last = 2 * MathF.Sqrt(1 + above.Z - right.X - forward.Y);
                return new Quaternion((above.X + right.Z) / last, (above.Y + forward.Z) / last, last / 4, (right.Y - forward.X) / last);
        }

        public Quaternion Mul(Quaternion b) => new Quaternion(W * b.X + X * b.W + Y * b.Z - Z * b.Y, W * b.Y - X * b.Z + Y * b.W + Z * b.X, W * b.Z + X * b.Y - Y * b.X + Z * b.W, W * b.W - X * b.X - Y * b.Y - Z * b.Z);

        public Quaternion Conjugate() => new Quaternion(-X, -Y, -Z, W);

        public float Dot(Quaternion b) => X * b.X + Y * b.Y + Z * b.Z + W * b.W;

        public Quaternion Inverse()
        {
                float squared = Dot(this);
                return new Quaternion(-X / squared, -Y / squared, -Z / squared, W / squared);
        }

        public float Length() => MathF.Sqrt(Dot(this));

        public Quaternion Normalize()
        {
                float size = Length();
                return size == 0 ? Identity : new Quaternion(X / size, Y / size, Z / size, W / size);
        }

        public Vector3 Rotate(Vector3 v)
        {
                float tx = 2 * (Y * v.Z - Z * v.Y);
                float ty = 2 * (Z * v.X - X * v.Z);
                float tz = 2 * (X * v.Y - Y * v.X);
                return new Vector3(v.X + W * tx + (Y * tz - Z * ty), v.Y + W * ty + (Z * tx - X * tz), v.Z + W * tz + (X * ty - Y * tx));
        }

        public Vector3 Right() => new Vector3(1 - 2 * (Y * Y + Z * Z), 2 * (X * Y + W * Z), 2 * (X * Z - W * Y));

        public Vector3 Forward() => new Vector3(2 * (X * Y - W * Z), 1 - 2 * (X * X + Z * Z), 2 * (Y * Z + W * X));

        public Vector3 Up() => new Vector3(2 * (X * Z + W * Y), 2 * (Y * Z - W * X), 1 - 2 * (X * X + Y * Y));

        public Vector3 ToEuler()
        {
                float pitch = MathF.Max(-1, MathF.Min(1, 2 * (Y * Z + W * X)));
                if (MathF.Abs(pitch) > 0.999999f) {
                        return new Vector3(MathF.Asin(pitch), 0, MathF.Atan2(2 * (X * Y + W * Z), 1 - 2 * (Y * Y + Z * Z)));
                }
                return new Vector3(MathF.Asin(pitch), MathF.Atan2(-2 * (X * Z - W * Y), 1 - 2 * (X * X + Y * Y)), MathF.Atan2(-2 * (X * Y - W * Z), 1 - 2 * (X * X + Z * Z)));
        }

        public Quaternion Slerp(Quaternion b, float t)
        {
                float cosine = Dot(b);
                float side = cosine < 0 ? -1 : 1;
                cosine *= side;
                float mine = 1 - t;
                float theirs = t;
                if (cosine < 0.9995f) {
                        float angle = MathF.Acos(cosine);
                        float sine = MathF.Sin(angle);
                        mine = MathF.Sin((1 - t) * angle) / sine;
                        theirs = MathF.Sin(t * angle) / sine;
                }
                theirs *= side;
                return new Quaternion(X * mine + b.X * theirs, Y * mine + b.Y * theirs, Z * mine + b.Z * theirs, W * mine + b.W * theirs).Normalize();
        }

        public bool Equals(Quaternion b, float tolerance = 1e-6f) => MathF.Abs(X - b.X) <= tolerance && MathF.Abs(Y - b.Y) <= tolerance && MathF.Abs(Z - b.Z) <= tolerance && MathF.Abs(W - b.W) <= tolerance;

        public override string ToString() => Engine.Text(X) + " " + Engine.Text(Y) + " " + Engine.Text(Z) + " " + Engine.Text(W);
}

public static class EngineMath {
        public static float Clamp(float value, float least, float most) => MathF.Min(MathF.Max(value, least), most);

        public static float Lerp(float from, float to, float t) => from + (to - from) * t;

        public static float ToRadians(float degrees) => degrees * MathF.PI / 180;

        public static float ToDegrees(float radians) => radians * 180 / MathF.PI;

        public static float WrapAngle(float angle)
        {
                float turned = angle % (2 * MathF.PI);
                return turned > MathF.PI ? turned - 2 * MathF.PI : turned <= -MathF.PI ? turned + 2 * MathF.PI : turned;
        }

        public static float AngleDifference(float from, float to) => WrapAngle(to - from);

        public static float MoveTowards(float from, float to, float step) => MathF.Abs(to - from) <= step ? to : from + MathF.Sign(to - from) * step;

        public static Vector3 ToWorld(Vector3 position, Quaternion rotation, Vector3 offset) => position.Add(rotation.Rotate(offset));

        public static Vector3 ToWorld(Vector3 position, float heading, Vector3 offset) => ToWorld(position, Quaternion.FromHeading(heading), offset);

        public static Vector3 ToLocal(Vector3 position, Quaternion rotation, Vector3 point) => rotation.Conjugate().Rotate(point.Sub(position));

        public static Vector3 ToLocal(Vector3 position, float heading, Vector3 point) => ToLocal(position, Quaternion.FromHeading(heading), point);
}

public sealed class Result {
        public bool Ok;
        public object Value;
        public string Error;
}

public sealed class ScriptCall {
        public int Status;
        public ulong[] Results = Array.Empty<ulong>();
        public bool Ok => Status == 1;
}

public sealed class ScriptHookCall {
        public int Hook = -1;
        public ulong[] Args = Array.Empty<ulong>();
        public ulong[] Results = Array.Empty<ulong>();
}

public sealed class GameImage {
        public ulong Base;
        public ulong Size;
}

public sealed class FunctionResult {
        public int Status;
        public ulong Value;
        public ulong Xmm;
        public bool Ok => Status == 1;
        public double AsDouble => BitConverter.Int64BitsToDouble((long)Xmm);
        public float AsFloat => BitConverter.Int32BitsToSingle((int)(uint)Xmm);
}

public sealed class TaskEnd {
        public int Status = -1;
        public byte[] Data = Array.Empty<byte>();

        public bool Ok => Status == 5;

        public bool Cancelled => Status == 6;

        public bool Boolean => Data.Length > 0 && Data[0] != 0;

        public int Integer
        {
                get {
                        byte[] bytes = new byte[4];
                        Array.Copy(Data, bytes, Math.Min(Data.Length, 4));
                        return BitConverter.ToInt32(bytes, 0);
                }
        }

        public ulong Wide
        {
                get {
                        byte[] bytes = new byte[8];
                        Array.Copy(Data, bytes, Math.Min(Data.Length, 8));
                        return BitConverter.ToUInt64(bytes, 0);
                }
        }

        public Entity Entity
        {
                get {
                        byte[] bytes = new byte[16];
                        Array.Copy(Data, bytes, Math.Min(Data.Length, 16));
                        return new Entity(BitConverter.ToUInt64(bytes, 0), BitConverter.ToUInt64(bytes, 8));
                }
        }
}

internal static unsafe class EngineHost {
        [DllImport("engine", EntryPoint = "log")]
        [WasmImportLinkage]
        public static extern void Log(int level, byte* text, uint size);

        [DllImport("engine", EntryPoint = "now")]
        [WasmImportLinkage]
        public static extern long Now();

        [DllImport("engine", EntryPoint = "native")]
        [WasmImportLinkage]
        public static extern int Native(ulong hash, ulong* args, uint count, uint outs, ulong* results, uint room);

        [DllImport("engine", EntryPoint = "native_text")]
        [WasmImportLinkage]
        public static extern void NativeText(uint index, byte* text, uint size);

        [DllImport("engine", EntryPoint = "native_ref")]
        [WasmImportLinkage]
        public static extern void NativeRef(uint index, void* data, uint size);

        [DllImport("engine", EntryPoint = "notify")]
        [WasmImportLinkage]
        public static extern void Notify(byte* text, uint size);

        [DllImport("engine", EntryPoint = "emit")]
        [WasmImportLinkage]
        public static extern int Emit(byte* to, uint toSize, byte* name, uint nameSize, byte* data, uint dataSize);

        [DllImport("engine", EntryPoint = "next_event")]
        [WasmImportLinkage]
        public static extern int NextEvent(byte* output, uint room);

        [DllImport("engine", EntryPoint = "export_call")]
        [WasmImportLinkage]
        public static extern int ExportCall(byte* resource, uint resourceSize, byte* name, uint nameSize, byte* data, uint dataSize);

        [DllImport("engine", EntryPoint = "export_args")]
        [WasmImportLinkage]
        public static extern int ExportArgs(byte* output, uint room);

        [DllImport("engine", EntryPoint = "export_return")]
        [WasmImportLinkage]
        public static extern void ExportReturn(int ok, byte* data, uint size);

        [DllImport("engine", EntryPoint = "export_result")]
        [WasmImportLinkage]
        public static extern int ExportResult(byte* output, uint room);

        [DllImport("engine", EntryPoint = "storage_get")]
        [WasmImportLinkage]
        public static extern int StorageGet(byte* key, uint keySize, byte* output, uint room);

        [DllImport("engine", EntryPoint = "storage_set")]
        [WasmImportLinkage]
        public static extern int StorageSet(byte* key, uint keySize, byte* value, uint valueSize);

        [DllImport("engine", EntryPoint = "storage_remove")]
        [WasmImportLinkage]
        public static extern int StorageRemove(byte* key, uint keySize);

        [DllImport("engine", EntryPoint = "storage_clear")]
        [WasmImportLinkage]
        public static extern void StorageClear();

        [DllImport("engine", EntryPoint = "storage_count")]
        [WasmImportLinkage]
        public static extern int StorageCount();

        [DllImport("engine", EntryPoint = "storage_key")]
        [WasmImportLinkage]
        public static extern int StorageKey(uint index, byte* output, uint room);

        [DllImport("engine", EntryPoint = "input")]
        [WasmImportLinkage]
        public static extern int Input(byte* output, uint room);

        [DllImport("engine", EntryPoint = "resource_name")]
        [WasmImportLinkage]
        public static extern int ResourceName(byte* output, uint room);

        [DllImport("engine", EntryPoint = "metadata")]
        [WasmImportLinkage]
        public static extern int Metadata(byte* resource, uint resourceSize, byte* key, uint keySize, byte* output, uint room);

        [DllImport("engine", EntryPoint = "global")]
        [WasmImportLinkage]
        public static extern int Global(uint hash, uint offset, void* data, uint width, int write);

        [DllImport("engine", EntryPoint = "script_call")]
        [WasmImportLinkage]
        public static extern int ScriptCall(uint hash, uint offset, ulong* args, uint argsSize, ulong* results, uint resultsSize);

        [DllImport("engine", EntryPoint = "script_hook")]
        [WasmImportLinkage]
        public static extern int ScriptHook(uint hash, uint offset, uint results);

        [DllImport("engine", EntryPoint = "script_hook_before")]
        [WasmImportLinkage]
        public static extern int ScriptHookBefore(uint hash, uint offset);

        [DllImport("engine", EntryPoint = "script_unhook")]
        [WasmImportLinkage]
        public static extern int ScriptUnhook(int hook);

        [DllImport("engine", EntryPoint = "hook_args")]
        [WasmImportLinkage]
        public static extern int HookArgs(ulong* args, uint room);

        [DllImport("engine", EntryPoint = "hook_return")]
        [WasmImportLinkage]
        public static extern void HookReturn(ulong* results, uint size);

        [DllImport("engine", EntryPoint = "game_image")]
        [WasmImportLinkage]
        public static extern int GameImage(ulong* image, uint room);

        [DllImport("engine", EntryPoint = "memory_read")]
        [WasmImportLinkage]
        public static extern int MemoryRead(ulong address, void* data, uint size);

        [DllImport("engine", EntryPoint = "memory_write")]
        [WasmImportLinkage]
        public static extern int MemoryWrite(ulong address, void* data, uint size);

        [DllImport("engine", EntryPoint = "memory_find")]
        [WasmImportLinkage]
        public static extern ulong MemoryFind(byte* pattern, uint length, uint index, ulong from, ulong size);

        [DllImport("engine", EntryPoint = "function_call")]
        [WasmImportLinkage]
        public static extern int FunctionCall(ulong address, ulong* args, uint count, uint xmmMask, ulong* result, uint room);

        [DllImport("engine", EntryPoint = "task_status")]
        [WasmImportLinkage]
        public static extern int TaskStatus(int task);

        [DllImport("engine", EntryPoint = "task_result")]
        [WasmImportLinkage]
        public static extern int TaskResult(int task, byte* output, uint room);

        [DllImport("engine", EntryPoint = "task_cancel")]
        [WasmImportLinkage]
        public static extern int TaskCancel(int task);

        [DllImport("engine", EntryPoint = "task_free")]
        [WasmImportLinkage]
        public static extern void TaskFree(int task);
}

public unsafe struct NativeCall {
        private fixed ulong args[32];
        private fixed ulong results[68];
        private uint count;
        private uint outs;
        private uint outCount;

        public void Put(int value)
        {
                args[count++] = (uint)value;
        }

        public void Put(ulong value)
        {
                args[count++] = value;
        }

        public void Put(bool value)
        {
                args[count++] = value ? 1ul : 0ul;
        }

        public void Put(float value)
        {
                args[count++] = BitConverter.SingleToUInt32Bits(value);
        }

        public void Put(Entity value)
        {
                args[count++] = value.Low;
                args[count++] = value.High;
        }

        public void Put(Vector3 value)
        {
                args[count++] = BitConverter.SingleToUInt32Bits(value.X) | (ulong)BitConverter.SingleToUInt32Bits(value.Y) << 32;
                args[count++] = BitConverter.SingleToUInt32Bits(value.Z);
        }

        public void Put(string value)
        {
                byte[] bytes = Encoding.UTF8.GetBytes(value ?? "");
                fixed (byte* at = bytes) {
                        EngineHost.NativeText(count, at, (uint)bytes.Length);
                }
                args[count++] = 0;
        }

        public static void Need(Any[] cells, int count, string name)
        {
                if (cells == null || cells.Length < count) {
                        throw new ArgumentException(name + " needs at least " + count + " cells", name);
                }
        }

        public void Ref(Any* cells, int cellCount)
        {
                EngineHost.NativeRef(count, cells, (uint)cellCount * 8);
                args[count++] = 0;
        }

        public void Ref(Vector3 value, Any* cells)
        {
                cells[0] = BitConverter.SingleToUInt32Bits(value.X) | (ulong)BitConverter.SingleToUInt32Bits(value.Y) << 32;
                cells[1] = BitConverter.SingleToUInt32Bits(value.Z);
                Ref(cells, 2);
        }

        public static Vector3 Vector(ulong low, ulong high) => new Vector3(BitConverter.UInt32BitsToSingle((uint)low), BitConverter.UInt32BitsToSingle((uint)(low >> 32)), BitConverter.UInt32BitsToSingle((uint)high));

        public void Out(ulong initial)
        {
                outs |= 1u << (int)count;
                outCount++;
                args[count++] = initial;
        }

        public void Out(int initial)
        {
                Out((ulong)(uint)initial);
        }

        public void Out(float initial)
        {
                Out((ulong)BitConverter.SingleToUInt32Bits(initial));
        }

        public void Out(bool initial)
        {
                Out(0ul);
        }

        public void Out(Vector3 initial)
        {
                Out(0ul);
        }

        public void Out(Entity initial)
        {
                Out(0ul);
        }

        private void Invoke(ulong hash)
        {
                fixed (ulong* given = args) {
                        fixed (ulong* taken = results) {
                                EngineHost.Native(hash, given, count, outs, taken, 4 + 2 * outCount);
                        }
                }
        }

        public void Run(ulong hash)
        {
                Invoke(hash);
        }

        public int RunInt(ulong hash)
        {
                Invoke(hash);
                return (int)(uint)results[0];
        }

        public bool RunBool(ulong hash)
        {
                Invoke(hash);
                return (byte)results[0] != 0;
        }

        public float RunFloat(ulong hash)
        {
                Invoke(hash);
                return BitConverter.UInt32BitsToSingle((uint)results[0]);
        }

        public Entity RunEntity(ulong hash)
        {
                Invoke(hash);
                return new Entity(results[0], results[1]);
        }

        public Vector3 RunVector(ulong hash)
        {
                Invoke(hash);
                return Vector(results[0], results[1]);
        }

        public ulong TookAny(int slot) => results[4 + 2 * slot];

        public int TookInt(int slot) => (int)(uint)results[4 + 2 * slot];

        public float TookFloat(int slot) => BitConverter.UInt32BitsToSingle((uint)results[4 + 2 * slot]);

        public bool TookBool(int slot) => (uint)results[4 + 2 * slot] != 0;

        public Entity TookEntity(int slot) => new Entity(results[4 + 2 * slot], results[5 + 2 * slot]);

        public Vector3 TookVector(int slot) => Vector(results[4 + 2 * slot], results[5 + 2 * slot]);
}

public static unsafe class Engine {
        private sealed class Timer {
                public ulong At;
                public ulong Every;
                public Action Run;
        }

        private sealed class Listener {
                public string Name;
                public bool Once;
                public Action<object[]> Run;
        }

        private static ulong now;
        private static ulong lastId;
        private static readonly SortedDictionary<ulong, Timer> timers = new();
        private static readonly SortedDictionary<ulong, Action> ticks = new();
        private static readonly List<Action> stops = new();
        private static readonly SortedDictionary<ulong, Action<int>> keyDowns = new();
        private static readonly SortedDictionary<ulong, Action<int>> keyUps = new();
        private static readonly byte[] input = new byte[380];
        private static readonly SortedDictionary<ulong, Listener> listeners = new();
        private static readonly Dictionary<string, Func<object[], object>> exports = new();
        private static readonly SortedDictionary<int, Action<TaskEnd>> tasks = new();
        private static readonly SortedDictionary<int, (int Results, Action<ScriptHookCall> Run)> hooks = new();
        private static string invoking = "";

        private static void Write(int level, string text)
        {
                byte[] bytes = Encoding.UTF8.GetBytes(text);
                fixed (byte* at = bytes) {
                        EngineHost.Log(level, at, (uint)bytes.Length);
                }
        }

        private static void Guarded(string what, Action run)
        {
                try {
                        run();
                } catch (Exception error) {
                        Write(2, what + " threw: " + error.Message);
                }
        }

        internal static string Text(object value)
        {
                switch (value) {
                case null:
                        return "nil";
                case bool flag:
                        return flag ? "true" : "false";
                case float single:
                        return single.ToString("0.00", CultureInfo.InvariantCulture);
                case double number:
                        return number.ToString("0.00", CultureInfo.InvariantCulture);
                case string text:
                        return text;
                case byte[] bytes:
                        return Encoding.UTF8.GetString(bytes);
                case IDictionary map: {
                        StringBuilder output = new StringBuilder("{");
                        foreach (DictionaryEntry pair in map) {
                                output.Append(output.Length > 1 ? ", " : "").Append(Text(pair.Key)).Append(": ").Append(Text(pair.Value));
                        }
                        return output.Append('}').ToString();
                }
                case IList list: {
                        StringBuilder output = new StringBuilder("[");
                        foreach (object item in list) {
                                output.Append(output.Length > 1 ? ", " : "").Append(Text(item));
                        }
                        return output.Append(']').ToString();
                }
                case IFormattable formattable:
                        return formattable.ToString(null, CultureInfo.InvariantCulture);
                default:
                        return value.ToString();
                }
        }

        private static string Joined(object[] values)
        {
                StringBuilder output = new StringBuilder();
                foreach (object value in values) {
                        output.Append(output.Length > 0 ? " " : "").Append(Text(value));
                }
                return output.ToString();
        }

        private static void Big(List<byte> output, ulong value, int size)
        {
                for (int shift = (size - 1) * 8; shift >= 0; shift -= 8) {
                        output.Add((byte)(value >> shift));
                }
        }

        private static void Sized(List<byte> output, byte small, byte b8, byte b16, byte b32, int size, int smallMost)
        {
                if (size <= smallMost && small != 0) {
                        output.Add((byte)(small | size));
                } else if (size <= 0xFF && b8 != 0) {
                        output.Add(b8);
                        Big(output, (ulong)size, 1);
                } else if (size <= 0xFFFF) {
                        output.Add(b16);
                        Big(output, (ulong)size, 2);
                } else {
                        output.Add(b32);
                        Big(output, (ulong)size, 4);
                }
        }

        private static void Little(List<byte> output, ulong value, int size)
        {
                for (int shift = 0; shift < size * 8; shift += 8) {
                        output.Add((byte)(value >> shift));
                }
        }

        private static void Pack(List<byte> output, object value, int depth)
        {
                if (depth > 32 || value == null) {
                        output.Add(0xC0);
                        return;
                }
                switch (value) {
                case bool flag:
                        output.Add((byte)(flag ? 0xC3 : 0xC2));
                        break;
                case string text: {
                        byte[] bytes = Encoding.UTF8.GetBytes(text);
                        Sized(output, 0xA0, 0xD9, 0xDA, 0xDB, bytes.Length, 31);
                        output.AddRange(bytes);
                        break;
                }
                case byte[] bytes:
                        Sized(output, 0, 0xC4, 0xC5, 0xC6, bytes.Length, 0);
                        output.AddRange(bytes);
                        break;
                case float single:
                        output.Add(0xCB);
                        Big(output, BitConverter.DoubleToUInt64Bits(single), 8);
                        break;
                case double number:
                        output.Add(0xCB);
                        Big(output, BitConverter.DoubleToUInt64Bits(number), 8);
                        break;
                case Vector3 vector:
                        output.Add(0xC7);
                        output.Add(12);
                        output.Add(21);
                        Little(output, BitConverter.SingleToUInt32Bits(vector.X), 4);
                        Little(output, BitConverter.SingleToUInt32Bits(vector.Y), 4);
                        Little(output, BitConverter.SingleToUInt32Bits(vector.Z), 4);
                        break;
                case Entity entity:
                        output.Add(0xD8);
                        output.Add(30);
                        Little(output, entity.Low, 8);
                        Little(output, entity.High, 8);
                        break;
                case ulong large when large > long.MaxValue:
                        output.Add(0xCF);
                        Big(output, large, 8);
                        break;
                case sbyte or byte or short or ushort or int or uint or long or ulong: {
                        long integer = Convert.ToInt64(value, CultureInfo.InvariantCulture);
                        if (integer >= 0 && integer <= 0x7F) {
                                output.Add((byte)integer);
                        } else if (integer < 0 && integer >= -32) {
                                output.Add((byte)(sbyte)integer);
                        } else {
                                output.Add(0xD3);
                                Big(output, (ulong)integer, 8);
                        }
                        break;
                }
                case IDictionary map:
                        Sized(output, 0x80, 0, 0xDE, 0xDF, map.Count, 15);
                        foreach (DictionaryEntry pair in map) {
                                Pack(output, pair.Key, depth + 1);
                                Pack(output, pair.Value, depth + 1);
                        }
                        break;
                case IList list:
                        Sized(output, 0x90, 0, 0xDC, 0xDD, list.Count, 15);
                        foreach (object item in list) {
                                Pack(output, item, depth + 1);
                        }
                        break;
                default:
                        output.Add(0xC0);
                        break;
                }
        }

        private static byte[] PackArgs(object[] args)
        {
                List<byte> output = new List<byte>();
                Sized(output, 0x90, 0, 0xDC, 0xDD, args.Length, 15);
                foreach (object arg in args) {
                        Pack(output, arg, 0);
                }
                return output.ToArray();
        }

        private sealed class Reader {
                private readonly byte[] data;
                private int at;
                public bool Failed;

                public Reader(byte[] data, int at)
                {
                        this.data = data;
                        this.at = at;
                }

                private bool Has(ulong size)
                {
                        Failed = Failed || size > (ulong)(data.Length - at);
                        return !Failed;
                }

                private ulong Read(int size)
                {
                        ulong value = 0;
                        if (!Has((ulong)size)) {
                                return 0;
                        }
                        for (int i = 0; i < size; i++) {
                                value = value << 8 | data[at++];
                        }
                        return value;
                }

                private byte[] Take(ulong size)
                {
                        if (!Has(size)) {
                                return Array.Empty<byte>();
                        }
                        byte[] output = new byte[size];
                        Array.Copy(data, at, output, 0, (int)size);
                        at += (int)size;
                        return output;
                }

                private static object Extension(sbyte type, byte[] bytes)
                {
                        if (type == 21 && bytes.Length >= 12) {
                                return new Vector3(BitConverter.ToSingle(bytes, 0), BitConverter.ToSingle(bytes, 4), BitConverter.ToSingle(bytes, 8));
                        }
                        if (type == 30 && bytes.Length == 16) {
                                return new Entity(BitConverter.ToUInt64(bytes, 0), BitConverter.ToUInt64(bytes, 8));
                        }
                        return null;
                }

                private object[] Items(ulong count, int depth)
                {
                        if (count > (ulong)(data.Length - at)) {
                                Failed = true;
                                return Array.Empty<object>();
                        }
                        object[] output = new object[count];
                        for (ulong i = 0; i < count && !Failed; i++) {
                                output[i] = Next(depth + 1);
                        }
                        return output;
                }

                private Dictionary<string, object> Pairs(ulong count, int depth)
                {
                        Dictionary<string, object> output = new Dictionary<string, object>();
                        if (count > (ulong)(data.Length - at)) {
                                Failed = true;
                                return output;
                        }
                        for (ulong i = 0; i < count && !Failed; i++) {
                                object key = Next(depth + 1);
                                output[Text(key)] = Next(depth + 1);
                        }
                        return output;
                }

                public object Next(int depth)
                {
                        if (!Has(1) || depth > 32) {
                                Failed = true;
                                return null;
                        }
                        byte lead = data[at++];
                        if (lead <= 0x7F) {
                                return (long)lead;
                        }
                        if (lead >= 0xE0) {
                                return (long)(sbyte)lead;
                        }
                        if ((lead & 0xE0) == 0xA0) {
                                return Encoding.UTF8.GetString(Take((ulong)(lead & 0x1F)));
                        }
                        if ((lead & 0xF0) == 0x90) {
                                return Items((ulong)(lead & 0x0F), depth);
                        }
                        if ((lead & 0xF0) == 0x80) {
                                return Pairs((ulong)(lead & 0x0F), depth);
                        }
                        switch (lead) {
                        case 0xC0:
                                return null;
                        case 0xC2:
                                return false;
                        case 0xC3:
                                return true;
                        case 0xC4:
                        case 0xC5:
                        case 0xC6:
                                return Take(Read(1 << (lead - 0xC4)));
                        case 0xC7:
                        case 0xC8:
                        case 0xC9: {
                                ulong size = Read(1 << (lead - 0xC7));
                                sbyte type = (sbyte)Read(1);
                                return Extension(type, Take(size));
                        }
                        case 0xCA:
                                return (double)BitConverter.UInt32BitsToSingle((uint)Read(4));
                        case 0xCB:
                                return BitConverter.UInt64BitsToDouble(Read(8));
                        case 0xCC:
                        case 0xCD:
                        case 0xCE:
                        case 0xCF:
                                return (long)Read(1 << (lead - 0xCC));
                        case 0xD0:
                                return (long)(sbyte)Read(1);
                        case 0xD1:
                                return (long)(short)Read(2);
                        case 0xD2:
                                return (long)(int)Read(4);
                        case 0xD3:
                                return (long)Read(8);
                        case 0xD4:
                        case 0xD5:
                        case 0xD6:
                        case 0xD7:
                        case 0xD8: {
                                sbyte type = (sbyte)Read(1);
                                return Extension(type, Take(1ul << (lead - 0xD4)));
                        }
                        case 0xD9:
                        case 0xDA:
                        case 0xDB:
                                return Encoding.UTF8.GetString(Take(Read(1 << (lead - 0xD9))));
                        case 0xDC:
                        case 0xDD:
                                return Items(Read(lead == 0xDC ? 2 : 4), depth);
                        case 0xDE:
                        case 0xDF:
                                return Pairs(Read(lead == 0xDE ? 2 : 4), depth);
                        default:
                                Failed = true;
                                return null;
                        }
                }
        }

        private static object Unpack(byte[] data, int at)
        {
                Reader reader = new Reader(data, at);
                object output = reader.Next(0);
                return reader.Failed ? null : output;
        }

        private static object[] UnpackArgs(byte[] data, int at) => Unpack(data, at) as object[] ?? Array.Empty<object>();

        private static string Received(byte[] record, ref int at)
        {
                if (record.Length - at < 4) {
                        at = record.Length;
                        return "";
                }
                int size = (int)Math.Min(BitConverter.ToUInt32(record, at), (uint)(record.Length - at - 4));
                at += 4;
                string output = Encoding.UTF8.GetString(record, at, size);
                at += size;
                return output;
        }

        private static byte[] Pulled(int which)
        {
                byte[] record = new byte[512];
                int size = 0;
                for (int round = 0; round < 2; round++) {
                        fixed (byte* at = record) {
                                size = which == 0 ? EngineHost.NextEvent(at, (uint)record.Length) : which == 1 ? EngineHost.ExportArgs(at, (uint)record.Length) : EngineHost.ExportResult(at, (uint)record.Length);
                        }
                        if (size <= record.Length) {
                                break;
                        }
                        record = new byte[size];
                }
                Array.Resize(ref record, size > 0 ? Math.Min(size, record.Length) : 0);
                return record;
        }

        public static T To<T>(object value)
        {
                if (value is T same) {
                        return same;
                }
                Type type = typeof(T);
                double number = value switch {
                        long integer => integer,
                        double real => real,
                        bool flag => flag ? 1 : 0,
                        _ => 0,
                };
                if (type == typeof(int)) {
                        return (T)(object)(int)number;
                }
                if (type == typeof(uint)) {
                        return (T)(object)(uint)(value is long whole ? whole : (long)number);
                }
                if (type == typeof(long)) {
                        return (T)(object)(value is long whole ? whole : (long)number);
                }
                if (type == typeof(ulong)) {
                        return (T)(object)(ulong)(value is long whole ? whole : (long)number);
                }
                if (type == typeof(short)) {
                        return (T)(object)(short)number;
                }
                if (type == typeof(ushort)) {
                        return (T)(object)(ushort)number;
                }
                if (type == typeof(byte)) {
                        return (T)(object)(byte)number;
                }
                if (type == typeof(sbyte)) {
                        return (T)(object)(sbyte)number;
                }
                if (type == typeof(float)) {
                        return (T)(object)(float)number;
                }
                if (type == typeof(double)) {
                        return (T)(object)number;
                }
                if (type == typeof(bool)) {
                        return (T)(object)(number != 0);
                }
                if (type == typeof(string)) {
                        return (T)(object)(value is byte[] bytes ? Encoding.UTF8.GetString(bytes) : "");
                }
                if (type == typeof(Vector3) && value is object[] items && items.Length >= 3) {
                        return (T)(object)new Vector3(To<float>(items[0]), To<float>(items[1]), To<float>(items[2]));
                }
                return default;
        }

        private static T Arg<T>(object[] args, int index) => To<T>(index < args.Length ? args[index] : null);

        private static Func<bool> Listen(string name, bool once, Action<object[]> run)
        {
                ulong id = ++lastId;
                listeners[id] = new Listener { Name = name, Once = once, Run = run };
                return () => listeners.Remove(id);
        }

        private static void Events()
        {
                for (byte[] record = Pulled(0); record.Length > 0; record = Pulled(0)) {
                        int at = 0;
                        string from = Received(record, ref at);
                        string name = Received(record, ref at);
                        object[] args = UnpackArgs(record, at);
                        List<ulong> heard = new List<ulong>();
                        foreach (KeyValuePair<ulong, Listener> pair in listeners) {
                                if (pair.Value.Name == name) {
                                        heard.Add(pair.Key);
                                }
                        }
                        foreach (ulong id in heard) {
                                if (!listeners.TryGetValue(id, out Listener listener)) {
                                        continue;
                                }
                                if (listener.Once) {
                                        listeners.Remove(id);
                                }
                                invoking = from;
                                Guarded("The " + name + " handler", () => listener.Run(args));
                        }
                        invoking = "";
                }
        }

        [UnmanagedCallersOnly(EntryPoint = "__engine_start")]
        private static void EngineStart()
        {
                now = NowMs();
                ReadInput();
                Guarded("The resource's start", Resource.Start);
        }

        [UnmanagedCallersOnly(EntryPoint = "__engine_tick")]
        private static void EngineTick(long time)
        {
                try {
                        now = (ulong)time;
                        Events();
                        ReadInput();
                        List<(int Key, bool Down)> changes = new List<(int, bool)>();
                        for (int vk = 1; vk < 256; vk++) {
                                if (InputBit(32, vk)) {
                                        changes.Add((vk, true));
                                }
                                if (InputBit(64, vk)) {
                                        changes.Add((vk, false));
                                }
                        }
                        foreach ((int key, bool down) in changes) {
                                foreach (Action<int> run in new List<Action<int>>((down ? keyDowns : keyUps).Values)) {
                                        Guarded(down ? "An OnKeyDown handler" : "An OnKeyUp handler", () => run(key));
                                }
                        }
                        foreach (Action run in new List<Action>(ticks.Values)) {
                                Guarded("An OnTick handler", run);
                        }
                        List<(Action<TaskEnd> Run, TaskEnd End)> ended = new List<(Action<TaskEnd>, TaskEnd)>();
                        foreach (KeyValuePair<int, Action<TaskEnd>> pair in new List<KeyValuePair<int, Action<TaskEnd>>>(tasks)) {
                                TaskEnd end = new TaskEnd { Status = EngineHost.TaskStatus(pair.Key) };
                                if (end.Status >= 0 && end.Status < 5) {
                                        continue;
                                }
                                if (end.Status == 5) {
                                        byte[] data = new byte[256];
                                        int size;
                                        fixed (byte* at = data) {
                                                size = EngineHost.TaskResult(pair.Key, at, (uint)data.Length);
                                        }
                                        Array.Resize(ref data, size > 0 && size <= data.Length ? size : 0);
                                        end.Data = data;
                                        end.Status = size >= 0 ? 5 : -1;
                                }
                                EngineHost.TaskFree(pair.Key);
                                tasks.Remove(pair.Key);
                                ended.Add((pair.Value, end));
                        }
                        foreach ((Action<TaskEnd> run, TaskEnd end) in ended) {
                                Guarded("An OnTaskEnd handler", () => run(end));
                        }
                        List<ulong> due = new List<ulong>();
                        foreach (KeyValuePair<ulong, Timer> pair in timers) {
                                if (pair.Value.At <= now) {
                                        due.Add(pair.Key);
                                }
                        }
                        foreach (ulong id in due) {
                                if (!timers.TryGetValue(id, out Timer timer)) {
                                        continue;
                                }
                                if (timer.Every != 0) {
                                        timer.At = now + timer.Every;
                                } else {
                                        timers.Remove(id);
                                }
                                Guarded("A timer", timer.Run);
                        }
                } catch (Exception error) {
                        Write(2, "The tick threw: " + error.Message);
                }
        }

        [UnmanagedCallersOnly(EntryPoint = "__engine_export")]
        private static void EngineExport()
        {
                byte[] reply = Array.Empty<byte>();
                bool ok = false;
                try {
                        byte[] record = Pulled(1);
                        int at = 0;
                        string caller = Received(record, ref at);
                        string name = Received(record, ref at);
                        object[] args = UnpackArgs(record, at);
                        List<byte> output = new List<byte>();
                        if (!exports.TryGetValue(name, out Func<object[], object> function)) {
                                Pack(output, "there is no export named " + name, 0);
                        } else {
                                string outer = invoking;
                                invoking = caller;
                                try {
                                        Pack(output, function(args), 0);
                                        ok = true;
                                } catch (Exception error) {
                                        output.Clear();
                                        Pack(output, "the export threw: " + error.Message, 0);
                                }
                                invoking = outer;
                        }
                        reply = output.ToArray();
                } catch (Exception error) {
                        List<byte> output = new List<byte>();
                        Pack(output, "the export threw: " + error.Message, 0);
                        reply = output.ToArray();
                        ok = false;
                }
                fixed (byte* at = reply) {
                        EngineHost.ExportReturn(ok ? 1 : 0, at, (uint)reply.Length);
                }
        }

        [UnmanagedCallersOnly(EntryPoint = "__engine_stop")]
        private static void EngineStop()
        {
                foreach (Action run in stops) {
                        Guarded("An OnStop handler", run);
                }
        }

        public static void Log(params object[] values) => Write(0, Joined(values));

        public static void Warn(params object[] values) => Write(1, Joined(values));

        public static void Error(params object[] values) => Write(2, Joined(values));

        public static void Notify(string text)
        {
                byte[] bytes = Encoding.UTF8.GetBytes(text ?? "");
                fixed (byte* at = bytes) {
                        EngineHost.Notify(at, (uint)bytes.Length);
                }
        }

        public static ulong NowMs() => (ulong)EngineHost.Now();

        public static ulong SetTimeout(ulong ms, Action run)
        {
                ulong id = ++lastId;
                timers[id] = new Timer { At = now + ms, Every = 0, Run = run };
                return id;
        }

        public static ulong SetInterval(ulong ms, Action run)
        {
                ulong id = ++lastId;
                ulong every = ms != 0 ? ms : 1;
                timers[id] = new Timer { At = now + every, Every = every, Run = run };
                return id;
        }

        public static bool ClearTimer(ulong id) => timers.Remove(id);

        public static ulong OnTick(Action run)
        {
                ulong id = ++lastId;
                ticks[id] = run;
                return id;
        }

        public static bool OffTick(ulong id) => ticks.Remove(id);

        public static class Storage {
                private static string Read(Func<IntPtr, uint, int> pull)
                {
                        int size = pull(IntPtr.Zero, 0);
                        if (size < 0) {
                                return null;
                        }
                        byte[] data = new byte[size];
                        fixed (byte* at = data) {
                                size = pull((IntPtr)at, (uint)data.Length);
                        }
                        return size >= 0 && size <= data.Length ? Encoding.UTF8.GetString(data, 0, size) : null;
                }

                public static string Get(string key)
                {
                        byte[] name = Encoding.UTF8.GetBytes(key ?? "");
                        return Read((output, room) => {
                                fixed (byte* at = name) {
                                        return EngineHost.StorageGet(at, (uint)name.Length, (byte*)output, room);
                                }
                        });
                }

                public static bool Set(string key, string value)
                {
                        byte[] name = Encoding.UTF8.GetBytes(key ?? "");
                        byte[] data = Encoding.UTF8.GetBytes(value ?? "");
                        fixed (byte* at = name, from = data) {
                                return EngineHost.StorageSet(at, (uint)name.Length, from, (uint)data.Length) == 1;
                        }
                }

                public static bool Remove(string key)
                {
                        byte[] name = Encoding.UTF8.GetBytes(key ?? "");
                        fixed (byte* at = name) {
                                return EngineHost.StorageRemove(at, (uint)name.Length) != 0;
                        }
                }

                public static void Clear() => EngineHost.StorageClear();

                public static int Count => EngineHost.StorageCount();

                public static string Key(int index) => index < 0 ? null : Read((output, room) => EngineHost.StorageKey((uint)index, (byte*)output, room));
        }

        public static bool OnTaskEnd(int task, Action<TaskEnd> run)
        {
                if (task <= 0) {
                        return false;
                }
                tasks[task] = run;
                return true;
        }

        public static bool CancelTask(int task) => EngineHost.TaskCancel(task) != 0;

        public static void OnStop(Action run) => stops.Add(run);

        public static Func<bool> OnKeyDown(Action<int> run)
        {
                ulong id = ++lastId;
                keyDowns[id] = run;
                return () => keyDowns.Remove(id);
        }

        public static Func<bool> OnKeyUp(Action<int> run)
        {
                ulong id = ++lastId;
                keyUps[id] = run;
                return () => keyUps.Remove(id);
        }

        private static void ReadInput()
        {
                fixed (byte* at = input) {
                        EngineHost.Input(at, (uint)input.Length);
                }
        }

        private static bool InputBit(int from, int vk) => vk > 0 && vk < 256 && (input[from + (vk >> 3)] >> (vk & 7) & 1) != 0;

        private static int InputInt(int at) => BitConverter.ToInt32(input, at);

        public static bool IsKeyDown(int vk) => InputBit(0, vk);

        public static bool IsKeyJustReleased(int vk) => InputBit(64, vk);

        public static float MouseWheel() => InputInt(96) / 120f;

        public static (int X, int Y) MouseMoved() => (InputInt(100), InputInt(104));

        public static (int X, int Y)? MousePosition() => InputInt(116) != 0 ? (InputInt(108), InputInt(112)) : null;

        public static string TypedText() => Encoding.UTF8.GetString(input, 124, Math.Clamp(InputInt(120), 0, 256));

        public static bool IsKeyJustPressed(int vk) => InputBit(32, vk);

        public static uint Joaat(string text)
        {
                uint hash = 0;
                foreach (byte c in Encoding.UTF8.GetBytes(text ?? "")) {
                        hash += (byte)(c >= 'A' && c <= 'Z' ? c + 32 : c);
                        hash += hash << 10;
                        hash ^= hash >> 6;
                }
                hash += hash << 3;
                hash ^= hash >> 11;
                hash += hash << 15;
                return hash;
        }

        public static T? GetGlobal<T>(string script, uint offset) where T : unmanaged
        {
                T value = default;
                if (sizeof(T) > 16 || EngineHost.Global(Joaat(script), offset, &value, (uint)sizeof(T), 0) == 0) {
                        return null;
                }
                return value;
        }

        public static bool SetGlobal<T>(string script, uint offset, T value) where T : unmanaged => sizeof(T) <= 16 && EngineHost.Global(Joaat(script), offset, &value, (uint)sizeof(T), 1) != 0;

        public static ScriptCall CallScriptFunction(string script, uint offset, ulong[] args, int results)
        {
                ScriptCall call = new ScriptCall { Results = new ulong[results] };
                fixed (ulong* given = args) {
                        fixed (ulong* taken = call.Results) {
                                call.Status = EngineHost.ScriptCall(Joaat(script), offset, given, (uint)(args.Length * 8), taken, (uint)(results * 8));
                        }
                }
                return call;
        }

        public static GameImage GameImage()
        {
                ulong* image = stackalloc ulong[2];
                EngineHost.GameImage(image, 16);
                return new GameImage { Base = image[0], Size = image[1] };
        }

        public static byte[] ReadBytes(ulong address, int size)
        {
                byte[] bytes = new byte[size];
                fixed (byte* at = bytes) {
                        return EngineHost.MemoryRead(address, at, (uint)size) == size ? bytes : Array.Empty<byte>();
                }
        }

        public static T? ReadMemory<T>(ulong address) where T : unmanaged
        {
                T value;
                return EngineHost.MemoryRead(address, &value, (uint)sizeof(T)) == sizeof(T) ? value : null;
        }

        public static bool WriteBytes(ulong address, byte[] bytes)
        {
                fixed (byte* at = bytes) {
                        return EngineHost.MemoryWrite(address, at, (uint)bytes.Length) == bytes.Length;
                }
        }

        public static bool WriteMemory<T>(ulong address, T value) where T : unmanaged
        {
                return EngineHost.MemoryWrite(address, &value, (uint)sizeof(T)) == sizeof(T);
        }

        public static ulong FindPattern(string pattern, uint index = 0, ulong from = 0, ulong size = 0)
        {
                byte[] text = System.Text.Encoding.ASCII.GetBytes(pattern);
                fixed (byte* at = text) {
                        return EngineHost.MemoryFind(at, (uint)text.Length, index, from, size);
                }
        }

        public static ulong ResolveRelative(ulong address, uint offset, uint length)
        {
                int? relative = ReadMemory<int>(address + offset);
                return relative.HasValue ? (ulong)((long)address + length + relative.Value) : 0;
        }

        public static FunctionResult CallFunction(ulong address, params object[] args)
        {
                if (args.Length > 16) {
                        throw new ArgumentException("a game function is called with at most 16 arguments");
                }
                ulong* cells = stackalloc ulong[17];
                uint mask = 0;
                for (int i = 0; i < args.Length; i++) {
                        switch (args[i]) {
                        case float f:
                                cells[i] = (uint)BitConverter.SingleToInt32Bits(f);
                                mask |= i < 4 ? 1u << i : 0;
                                break;
                        case double d:
                                cells[i] = (ulong)BitConverter.DoubleToInt64Bits(d);
                                mask |= i < 4 ? 1u << i : 0;
                                break;
                        case bool b:
                                cells[i] = b ? 1ul : 0ul;
                                break;
                        case ulong u:
                                cells[i] = u;
                                break;
                        default:
                                cells[i] = (ulong)Convert.ToInt64(args[i]);
                                break;
                        }
                }
                ulong* result = stackalloc ulong[2];
                int status = EngineHost.FunctionCall(address, cells, (uint)args.Length, mask, result, 16);
                return new FunctionResult { Status = status, Value = result[0], Xmm = result[1] };
        }

        public static int HookScriptFunction(string script, uint offset, int results, Action<ScriptHookCall> handler)
        {
                int hook = EngineHost.ScriptHook(Joaat(script), offset, (uint)results);
                if (hook >= 0) {
                        hooks[hook] = (results, handler);
                }
                return hook;
        }

        public static int HookScriptFunctionBefore(string script, uint offset, Action<ScriptHookCall> handler)
        {
                int hook = EngineHost.ScriptHookBefore(Joaat(script), offset);
                if (hook >= 0) {
                        hooks[hook] = (-1, handler);
                }
                return hook;
        }

        public static bool UnhookScriptFunction(int hook)
        {
                hooks.Remove(hook);
                return EngineHost.ScriptUnhook(hook) != 0;
        }

        [UnmanagedCallersOnly(EntryPoint = "__engine_hook")]
        private static void EngineHook(int hook)
        {
                if (!hooks.TryGetValue(hook, out (int Results, Action<ScriptHookCall> Run) entry)) {
                        return;
                }
                bool before = entry.Results < 0;
                ScriptHookCall call = new ScriptHookCall { Hook = hook, Args = new ulong[256], Results = new ulong[before ? 0 : entry.Results] };
                int bytes;
                fixed (ulong* at = call.Args) {
                        bytes = EngineHost.HookArgs(at, (uint)(call.Args.Length * 8));
                }
                ulong[] args = call.Args;
                Array.Resize(ref args, bytes > 0 ? bytes / 8 : 0);
                call.Args = args;
                Guarded("A script hook", () => entry.Run(call));
                ulong[] results = before ? call.Args : call.Results.Length == entry.Results ? call.Results : new ulong[entry.Results];
                fixed (ulong* given = results) {
                        EngineHost.HookReturn(given, (uint)(results.Length * 8));
                }
        }

        public static Func<bool> On(string name, Action handler) => Listen(name, false, args => handler());

        public static Func<bool> On(string name, Action<object[]> handler) => Listen(name, false, handler);

        public static Func<bool> On<T1>(string name, Action<T1> handler) => Listen(name, false, args => handler(Arg<T1>(args, 0)));

        public static Func<bool> On<T1, T2>(string name, Action<T1, T2> handler) => Listen(name, false, args => handler(Arg<T1>(args, 0), Arg<T2>(args, 1)));

        public static Func<bool> On<T1, T2, T3>(string name, Action<T1, T2, T3> handler) => Listen(name, false, args => handler(Arg<T1>(args, 0), Arg<T2>(args, 1), Arg<T3>(args, 2)));

        public static Func<bool> On<T1, T2, T3, T4>(string name, Action<T1, T2, T3, T4> handler) => Listen(name, false, args => handler(Arg<T1>(args, 0), Arg<T2>(args, 1), Arg<T3>(args, 2), Arg<T4>(args, 3)));

        public static Func<bool> Once(string name, Action handler) => Listen(name, true, args => handler());

        public static Func<bool> Once(string name, Action<object[]> handler) => Listen(name, true, handler);

        public static Func<bool> Once<T1>(string name, Action<T1> handler) => Listen(name, true, args => handler(Arg<T1>(args, 0)));

        public static Func<bool> Once<T1, T2>(string name, Action<T1, T2> handler) => Listen(name, true, args => handler(Arg<T1>(args, 0), Arg<T2>(args, 1)));

        public static Func<bool> Once<T1, T2, T3>(string name, Action<T1, T2, T3> handler) => Listen(name, true, args => handler(Arg<T1>(args, 0), Arg<T2>(args, 1), Arg<T3>(args, 2)));

        public static Func<bool> Once<T1, T2, T3, T4>(string name, Action<T1, T2, T3, T4> handler) => Listen(name, true, args => handler(Arg<T1>(args, 0), Arg<T2>(args, 1), Arg<T3>(args, 2), Arg<T4>(args, 3)));

        public static bool EmitTo(string resource, string name, params object[] args)
        {
                byte[] to = Encoding.UTF8.GetBytes(resource ?? "");
                byte[] called = Encoding.UTF8.GetBytes(name ?? "");
                byte[] data = PackArgs(args);
                fixed (byte* toAt = to) {
                        fixed (byte* nameAt = called) {
                                fixed (byte* dataAt = data) {
                                        return EngineHost.Emit(toAt, (uint)to.Length, nameAt, (uint)called.Length, dataAt, (uint)data.Length) != 0;
                                }
                        }
                }
        }

        public static bool Emit(string name, params object[] args) => EmitTo("", name, args);

        public static void AddExport(string name, Func<object[], object> function) => exports[name] = function;

        public static void AddExport(string name, Action function) => exports[name] = args => {
                function();
                return null;
        };

        public static void AddExport<T1>(string name, Action<T1> function) => exports[name] = args => {
                function(Arg<T1>(args, 0));
                return null;
        };

        public static void AddExport<T1, T2>(string name, Action<T1, T2> function) => exports[name] = args => {
                function(Arg<T1>(args, 0), Arg<T2>(args, 1));
                return null;
        };

        public static void AddExport<TResult>(string name, Func<TResult> function) => exports[name] = args => function();

        public static void AddExport<T1, TResult>(string name, Func<T1, TResult> function) => exports[name] = args => function(Arg<T1>(args, 0));

        public static void AddExport<T1, T2, TResult>(string name, Func<T1, T2, TResult> function) => exports[name] = args => function(Arg<T1>(args, 0), Arg<T2>(args, 1));

        public static void AddExport<T1, T2, T3, TResult>(string name, Func<T1, T2, T3, TResult> function) => exports[name] = args => function(Arg<T1>(args, 0), Arg<T2>(args, 1), Arg<T3>(args, 2));

        public static Result CallExport(string resource, string name, params object[] args)
        {
                byte[] target = Encoding.UTF8.GetBytes(resource ?? "");
                byte[] called = Encoding.UTF8.GetBytes(name ?? "");
                byte[] data = PackArgs(args);
                int status;
                fixed (byte* targetAt = target) {
                        fixed (byte* nameAt = called) {
                                fixed (byte* dataAt = data) {
                                        status = EngineHost.ExportCall(targetAt, (uint)target.Length, nameAt, (uint)called.Length, dataAt, (uint)data.Length);
                                }
                        }
                }
                object value = Unpack(Pulled(2), 0);
                return status == 1 ? new Result { Ok = true, Value = value, Error = "" } : new Result { Ok = false, Value = null, Error = value as string ?? "" };
        }

        public static string GetCurrentResourceName()
        {
                byte[] name = new byte[128];
                int size;
                fixed (byte* at = name) {
                        size = EngineHost.ResourceName(at, (uint)name.Length);
                }
                return size > 0 && size <= name.Length ? Encoding.UTF8.GetString(name, 0, size) : "";
        }

        public static string GetResourceMetadata(string resource, string key)
        {
                byte[] target = Encoding.UTF8.GetBytes(resource ?? "");
                byte[] wanted = Encoding.UTF8.GetBytes(key ?? "");
                byte[] value = new byte[1024];
                int size;
                fixed (byte* targetAt = target) {
                        fixed (byte* keyAt = wanted) {
                                fixed (byte* valueAt = value) {
                                        size = EngineHost.Metadata(targetAt, (uint)target.Length, keyAt, (uint)wanted.Length, valueAt, (uint)value.Length);
                                }
                        }
                }
                return size < 0 ? null : Encoding.UTF8.GetString(value, 0, Math.Min(size, value.Length));
        }

        public static string GetInvokingResource() => invoking;
}
