#include <scripthook.h>
#include "report/report.h"

void math()
{
        Vector3 at{ 1.0f, 2.0f, 3.0f };
        Quaternion turned = Quaternion::fromEuler({ 0.1f, 0.2f, 0.3f });
        engine::log("math len", at.length(), "heading", at.heading(), "euler", turned.toEuler(), "world", engine::math::toWorld(at, Quaternion::fromHeading(1.5707963f), Vector3::forward()), "wrap", engine::math::wrapAngle(7.0f), "slerp", turned.slerp(Quaternion{}, 0.5f).w, "look", Quaternion::lookAt(Vector3::right()).z);
}
