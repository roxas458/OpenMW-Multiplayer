#include <components/openmw-mp/ModCompatibility.hpp>
#include <components/openmw-mp/NetworkMessages.hpp>
#include <components/openmw-mp/Packets/BasePacket.hpp>
#include <iostream>

class ProbePacket final : public mwmp::BasePacket
{
public:
    ProbePacket() : BasePacket(nullptr) { packetID = ID_SYSTEM_HANDSHAKE; }
};

int main()
{
    using namespace mwmp;
    const ModManifest required{{"Morrowind.esm", {1}}, {"New Lands.omwaddon", {2, 3}}, {"Gameplay.omwscripts", {4}}};
    const ModManifest matching{{"morrowind.ESM", {1}}, {"New Lands.omwaddon", {3}}, {"Gameplay.omwscripts", {4}}};
    if (!validModManifest(required, false) || !validModManifest(matching, true)
        || !compareModManifests(matching, required).empty()) return 6;
    auto wrong = matching;
    std::swap(wrong[0], wrong[1]);
    wrong[2].second[0] = 9;
    const auto issues = compareModManifests(wrong, required);
    if (issues.size() != 3 || issues.back().reason != ModMismatch::Checksum) return 7;
    wrong = matching; wrong.pop_back(); wrong.push_back({"Other.esp", {4}});
    if (compareModManifests(wrong, required).size() != 2) return 8;
    wrong = matching; wrong.erase(wrong.begin());
    const auto missing = compareModManifests(wrong, required);
    if (missing.size() != 1 || missing.front().reason != ModMismatch::Missing) return 10;
    wrong = matching; wrong.insert(wrong.begin(), {"Extra.esp", {4}});
    const auto extra = compareModManifests(wrong, required);
    if (extra.size() != 1 || extra.front().reason != ModMismatch::Extra) return 11;
    wrong = matching; wrong.push_back({"MORROWIND.ESM", {1}});
    if (validModManifest(wrong, true) || validModFileName("../bad.esp")
        || !builtinModFile("BUILTIN.OMWSCRIPTS") || modFileKind("Gameplay.OMWSCRIPTS") != ModFileKind::Lua) return 9;
    std::cout << "MT_MOD_COMPATIBILITY_OK\n";
    ProbePacket packet;
    if (packet.isPacketValid() || packet.Send() != 0)
    {
        std::cerr << "Unconfigured packet unexpectedly ready\n";
        return 1;
    }
    packet.Read();
    if (packet.isPacketValid())
        return 2;

    RakNet::RakNetGUID expected(123456);
    packet.setGUID(expected);
    RakNet::BitStream encoded;
    packet.Packet(&encoded, true);
    if (!packet.isPacketValid() || encoded.GetNumberOfBytesUsed() != packet.headerSize())
        return 3;

    unsigned char id = 0;
    RakNet::RakNetGUID actual;
    if (!encoded.Read(id) || !encoded.Read(actual)
        || id != ID_SYSTEM_HANDSHAKE || actual != expected)
        return 4;

    packet.Packet(nullptr, true);
    if (packet.isPacketValid())
        return 5;
    std::cout << "Original TES3MP packet header round-trip passed\n";
    return 0;
}
