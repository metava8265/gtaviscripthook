using System.Runtime.InteropServices;

public static class Resource {
        public static void Start()
        {
                Engine.Log("dotnettest started as", Engine.GetCurrentResourceName(), "version", Engine.GetResourceMetadata("", "version") ?? "none", "on", RuntimeInformation.FrameworkDescription);
                Engine.Log("joaat adder", Engine.Joaat("adder"));
                Vector3 at = new Vector3(1, 2, 3);
                Quaternion turned = Quaternion.FromEuler(new Vector3(0.1f, 0.2f, 0.3f));
                Engine.Log("math len", at.Length(), "heading", at.Heading(), "euler", turned.ToEuler(), "world", EngineMath.ToWorld(at, Quaternion.FromHeading(1.5707963f), Vector3.Forward), "wrap", EngineMath.WrapAngle(7), "slerp", turned.Slerp(Quaternion.Identity, 0.5f).W, "look", Quaternion.LookAt(Vector3.Right).Z);
                Engine.AddExport("hello", (string who) => "hello " + who + ", from .NET");
                Engine.On("greet", (string who) => Engine.Log("greeted by", who, "from", Engine.GetInvokingResource()));
                Engine.OnKeyDown(key => {
                        if (key == 0x78) {
                                Engine.Log("F9 went down");
                                throw new System.InvalidOperationException("dotnettest threw on purpose");
                        }
                });
                Engine.OnStop(() => Engine.Log("dotnettest stopped"));
                ulong started = Engine.NowMs();
                int waited = _UNNAMED._0X61AFCD525911DC6C(1, 2000, 0, 0);
                Engine.OnTaskEnd(waited, end => Engine.Log("task wait ended with status", end.Status, "after", Engine.NowMs() - started, "ms"));
                int runs = int.Parse(Engine.Storage.Get("runs") ?? "0") + 1;
                Engine.Log("storage runs", runs, "kept", Engine.Storage.Set("runs", runs.ToString()), "keys", Engine.Storage.Count);
                Engine.SetInterval(5000, () => {
                        Entity me = PLAYER.PLAYER_PED_ID();
                        Vector3 at = ENTITY.GET_ENTITY_COORDS(me, 1);
                        Engine.Log("player", me, "is at", at, "on thread", SCRIPT.GET_ID_OF_THIS_THREAD(), "shared global 0", Engine.GetGlobal<int>("shared", 0)?.ToString() ?? "unreadable");
                        Result pong = Engine.CallExport("bloodtest", "ping");
                        Engine.Log("bloodtest's ping export answered", pong.Ok ? pong.Value : pong.Error);
                        Engine.Emit("fromDotnet", at, me, 42, "text");
                });
        }
}
