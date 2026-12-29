public static class Report {
        public static void Math()
        {
                Vector3 at = new Vector3(1, 2, 3);
                Quaternion turned = Quaternion.FromEuler(new Vector3(0.1f, 0.2f, 0.3f));
                Engine.Log("math len", at.Length(), "heading", at.Heading(), "euler", turned.ToEuler(), "world", EngineMath.ToWorld(at, Quaternion.FromHeading(1.5707963f), Vector3.Forward), "wrap", EngineMath.WrapAngle(7), "slerp", turned.Slerp(Quaternion.Identity, 0.5f).W, "look", Quaternion.LookAt(Vector3.Right).Z);
        }
}
