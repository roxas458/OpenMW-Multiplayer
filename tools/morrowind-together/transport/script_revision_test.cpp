#include <apps/openmw/mwmp/ScriptSyncBridge.hpp>
#include <limits>

int main()
{
    mwmp::ScriptSyncBridge bridge;
    const std::string id = "mt_shared_mod_fixture_value";
    mwmp::GlobalCheckpoint cp{9007199254740993ull, 1, {{id, {'l', 2}}}};
    if (bridge.request(id, 2, 3, "9007199254740993")) return 1;
    bridge.publish(true, false, cp);
    if (bridge.request(id, 2, 3, "9007199254740993")) return 2;
    bridge.publish(true, true, cp);
    if (bridge.request(id, 2, 3, "9007199254740992")) return 3;
    if (!bridge.request(id, 2, 3, "9007199254740993")) return 4;
    if (bridge.request(id, 2, 4, "9007199254740993")) return 5;
    ++cp.revision;
    bridge.publish(true, true, cp);
    if (bridge.take(cp, true)) return 6;
    if (bridge.request(id, 2, 3, "9007199254740993")) return 7;
    if (!bridge.request(id, 2, 3, "9007199254740994")) return 8;
    auto change = bridge.take(cp, true);
    if (!change || change->revision != cp.revision || change->desired.value != 3) return 9;
    if (!bridge.request(id, 2, 3)) return 10;
    bridge.publish(true, false, cp);
    if (bridge.take(cp, true)) return 12;
    bridge.publish(true, true, cp);
    if (!bridge.request(id, 2, 3)) return 13;
    bridge.reset();
    if (bridge.take(cp, true) || bridge.view().ready) return 11;
    return 0;
}
