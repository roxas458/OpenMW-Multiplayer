#pragma once
#include "ClientSession.hpp"
#include "NativeContainerSync.hpp"
#include "PlayerInventoryCapture.hpp"
#include "NativeNpcInventoryEvidence.hpp"
#include <components/openmw-mp/StartupTransferRecovery.hpp>
#include "../mwmechanics/creaturestats.hpp"
#include "../mwbase/windowmanager.hpp"

namespace mwmp
{
    inline bool handleNpcLoot(ClientSession& session, const MWWorld::Ptr& player,
        const MWWorld::Ptr& ptr, MWBase::MtContainerAction action, const MWWorld::Ptr& item, int count)
    {
        using Action = MWBase::MtContainerAction;
        if (action == Action::Inspect) return true; // also marks corpse disposal as managed
        const auto refuse = [](const char* reason) {
            MWBase::Environment::get().getWindowManager()->messageBox(reason);
            return true;
        };
        if (action == Action::Put || player.isEmpty() || !ptr.isInCell() || session.pendingTransfer()
            || !ptr.getCellRef().hasContentFile() || !ptr.getClass().getScript(ptr).empty()
            || ptr.getRefData().getLuaScripts())
            return refuse("[MT] NPC inventory action unavailable.");
        const auto cell = captureCell(*ptr.getCell()->getCell());
        const auto ref = ptr.getCellRef().getRefNum();
        NpcState actor{ref.mContentFile, ref.mIndex, ptr.getCellRef().getRefId().toString()};
        const auto local = captureNpcInventoryEvidence(ptr, cell, actor);
        const auto* saved = session.sharedCorpseInventory(cell, {ref.mContentFile, ref.mIndex});
        const auto inventory = captureInventory(player);
        if (!local || !saved || *local != *saved || !inventory)
            return refuse("[MT] Wait for the shared NPC inventory to synchronize.");
        const auto op = action == Action::TakeAll ? ContainerOp::NpcTakeAll : ContainerOp::NpcTake;
        std::string key;
        if (op == ContainerOp::NpcTake)
        {
            if (count <= 0 || item.isEmpty() || item.getContainerStore() != &ptr.getClass().getContainerStore(ptr)
                || item.getCellRef().getCount(false) < count)
                return refuse("[MT] The selected NPC stack changed.");
            const auto native = nativeStackKey(item);
            if (!native) return refuse("[MT] Unsupported NPC item.");
            key = *native;
        }
        if (!session.requestNpcLoot(*local, op, key, op == ContainerOp::NpcTakeAll ? 0u : static_cast<unsigned>(count), *inventory))
            return refuse("[MT] NPC loot transaction unavailable. Try again after synchronization.");
        return true;
    }

    inline bool handleContainerAction(ClientSession& session, const MWWorld::Ptr& player,
        const MWWorld::Ptr& ptr, MWBase::MtContainerAction action, const MWWorld::Ptr& item, int count)
    {
        using Action = MWBase::MtContainerAction;
        if (ptr.isEmpty() || !ptr.isInCell()) return action != Action::Inspect;
        if (ptr.getClass().isActor() && ptr.getClass().getCreatureStats(ptr).isDead())
            return handleNpcLoot(session, player, ptr, action, item, count);
        const auto cell = captureCell(*ptr.getCell()->getCell());
        const auto ref = ptr.getCellRef().getRefNum();
        const auto* authoritative = session.sharedContainer(cell, {ref.mContentFile, ref.mIndex},
            ptr.getCellRef().getRefId().toString());
        const bool shared = ordinarySharedContainer(ptr);
        if (action == Action::Inspect)
        {
            if (!shareableContainerLock(ptr) || !authoritative || player.isEmpty() || !player.isInCell()
                || captureCell(*player.getCell()->getCell()) != cell || session.pendingTransfer()) return false;
            // The archive/live match already excludes locked or armed containers.
            // Mirror that accepted lock state before reconciling inventory; never
            // execute a native unlock script or open on local state alone.
            if (authoritative->door.present) applyNativeContainerLock(ptr, cell, *authoritative);
            if (!ordinarySharedContainer(ptr)) return false;
            if (captureNativeContainer(ptr) != authoritative->container)
                applyNativeContainer(ptr, cell, *authoritative);
            const auto verified = captureObjectState(ptr, cell);
            return verified && verified->container == authoritative->container
                && (!authoritative->door.present || verified->door == authoritative->door);
        }
        // Preserve the original owner-only path for stores that cannot be represented.
        // Never allow a guest to fall through to a local mutation, even at lease expiry.
        if (!shared && !shareableContainerLock(ptr) && session.hasLocalObjectAuthority(cell)) return false;
        const auto refuse = [](const char* reason) {
            MWBase::Environment::get().getWindowManager()->messageBox(reason);
            return true;
        };
        if (!shared || !authoritative || player.isEmpty() || session.pendingTransfer())
            return refuse("OpenMW Multiplayer: waiting for shared container state.");
        if (!player.isInCell() || captureCell(*player.getCell()->getCell()) != cell)
            return refuse("OpenMW Multiplayer: container is no longer in the current cell.");
        const auto box = captureObjectState(ptr, cell);
        const auto inventory = captureInventory(player);
        if (!box || !inventory || box->container != authoritative->container || box->door != authoritative->door)
            return refuse("OpenMW Multiplayer: inventory or lock state changed. Check the contents again.");
        const auto op = action == Action::TakeAll ? ContainerOp::TakeAll
            : action == Action::Put ? ContainerOp::Put : ContainerOp::Take;
        std::string id;
        if (op != ContainerOp::TakeAll)
        {
            const auto key = nativeStackKey(item);
            if (count < 1 || !key || item.getCellRef().getCount(false) < count)
                return refuse("OpenMW Multiplayer: this stack cannot be transferred.");
            id = *key;
            if (op == ContainerOp::Put)
            {
                auto& store = player.getClass().getInventoryStore(player);
                if (item.getContainerStore() != &store || store.isEquipped(item))
                    return refuse("OpenMW Multiplayer: unequip this item first.");
            }
            else if (item.getContainerStore() != &ptr.getClass().getContainerStore(ptr))
                return refuse("OpenMW Multiplayer: the selected stack changed.");
        }
        // Reserve only after both revisions, stack limits and the outgoing
        // packet have passed validation. A failed send restores the same ID.
        int reserved = 0;
        const auto reserve = [&] {
            auto& store = player.getClass().getInventoryStore(player);
            reserved = store.remove(item, count, false);
            return reserved == count;
        };
        const bool sent = session.requestContainerTransfer(cell, *box, op, id,
            static_cast<std::uint32_t>(count), *inventory, reserve);
        if (reserved > 0)
        {
            if (!sent)
            {
                MWWorld::ContainerStore& store = player.getClass().getInventoryStore(player);
                if (!addNativeStack(store, id, reserved) || captureInventory(player) != inventory)
                    throw std::runtime_error("[MT] Reserved container deposit rollback differs from original inventory");
            }
            MWBase::Environment::get().getWindowManager()->inventoryUpdated(player);
        }
        if (!sent)
            return refuse("OpenMW Multiplayer: transfer unavailable. Check stack limits and try again after sync.");
        return true;
    }

    // Both host and guest request the same server transaction. Never perform
    // a local inventory addition before the canonical world count is committed.
    inline bool handleGroundTake(ClientSession& session, const MWWorld::Ptr& player, const MWWorld::Ptr& ptr,
        std::optional<ObjectKey> sharedKey = std::nullopt)
    {
        // A registered shared drop must never fall through to a vanilla
        // pickup if its native representation becomes invalid or unsupported.
        // A transiently unbound generated replica is not a local pickup.
        const bool replica = !ptr.isEmpty() && ptr.getRefData().isMtObjectReplica();
        if (ptr.isEmpty() || !ptr.isInCell() || (!ptr.getCellRef().hasContentFile() && !sharedKey)
            || !ptr.getRefData().isEnabled()) return sharedKey.has_value() || replica;
        const auto key = nativeStackKey(ptr);
        if (!key || (!sharedKey && key->starts_with(itemVariantPrefix))) return sharedKey.has_value() || replica;
        const auto cell = captureCell(*ptr.getCell()->getCell());
        std::optional<ObjectState> object;
        if (sharedKey)
        {
            if (const auto* saved = session.sharedGroundStack(cell, *sharedKey, *key))
            {
                object = *saved;
                if (ptr.getCellRef().getCount() != static_cast<int>(saved->count)) return true;
            }
        }
        else object = captureObjectState(ptr, cell);
        if (!object || object->kind != ObjectKind::GroundItem)
        {
            // A supported static stack that failed snapshot validation is not
            // safe for a local pickup, even if this client owns the cell.
            MWBase::Environment::get().getWindowManager()->messageBox(
                "[MT] Ground item state is unavailable. Wait for synchronization.");
            return true;
        }
        const auto refuse = [](const char* reason) {
            MWBase::Environment::get().getWindowManager()->messageBox(reason);
            return true;
        };
        if (player.isEmpty() || !player.isInCell() || !session.isConnected() || session.pendingTransfer()
            || captureCell(*player.getCell()->getCell()) != cell)
            return refuse("OpenMW Multiplayer: wait for the pending pickup or world synchronization.");
        const auto* live = session.sharedGroundStack(cell, objectKey(*object), object->baseId);
        const auto inventory = captureInventory(player);
        if (!object->count || !live || live->count != object->count || !inventory)
            return refuse("OpenMW Multiplayer: item unavailable or waiting for the shared world state.");
        if (!session.requestContainerTransfer(cell, *object, ContainerOp::GroundTake,
                *key, object->count, *inventory))
            return refuse("OpenMW Multiplayer: pickup waiting for inventory synchronization. Try again.");
        return true;
    }

    inline bool handleGroundDrop(ClientSession& session, const MWWorld::Ptr& player, const MWWorld::Ptr& item,
        int count, const ESM::Position& position)
    {
        const auto refuse = [](const char* reason) {
            MWBase::Environment::get().getWindowManager()->messageBox(reason);
            return true;
        };
        const auto stackKey = nativeStackKey(item);
        if (!stackKey) return false;
        if (player.isEmpty() || !player.isInCell() || count <= 0 || count > item.getCellRef().getCount(false)
            || !session.isConnected() || session.pendingTransfer()) return refuse("[MT] Wait for the shared inventory.");
        const auto cell = captureCell(*player.getCell()->getCell());
        const auto saved = session.cellProgress().find(cell);
        if (saved == session.cellProgress().end() || !saved->second.archive
            || saved->second.revision >= std::numeric_limits<std::uint32_t>::max()) return refuse("[MT] Waiting for cell state.");
        auto& store = player.getClass().getInventoryStore(player);
        if (item.getContainerStore() != &store || store.isEquipped(item)) return refuse("[MT] Unequip this item first.");
        const auto inventory = captureInventory(player);
        if (!inventory) return refuse("[MT] Unsupported inventory.");
        const auto& id = *stackKey;
        ObjectState drop{sharedDropFile, static_cast<std::uint32_t>(saved->second.revision + 1), id,
            ObjectKind::GroundItem, true, static_cast<std::uint32_t>(count)};
        for (unsigned i = 0; i < 3; ++i) drop.position[i] = position.pos[i];
        int reserved = 0;
        const auto reserve = [&] { reserved = store.remove(item, count, false); return reserved == count; };
        const bool sent = session.requestContainerTransfer(cell, drop, ContainerOp::GroundDrop, id,
            static_cast<std::uint32_t>(count), *inventory, reserve);
        if (!sent && reserved > 0 && !addNativeStack(store, id, reserved))
            throw std::runtime_error("[MT] Failed to restore reserved drop instance");
        // Failed/partial native reservations must not silently look settled.
        // The checkpoint hook retains its journal until confirmed recovery.
        if (!sent && reserved > 0 && captureInventory(player) != inventory)
            throw std::runtime_error("[MT] Drop reservation rollback differs from original inventory");
        if (reserved > 0) MWBase::Environment::get().getWindowManager()->inventoryUpdated(player);
        if (!sent) return refuse("[MT] Drop unavailable. Wait for synchronization or choose another location.");
        return true;
    }

    inline bool applyStartupTransferRecovery(const MWWorld::Ptr& player,
        const StartupTransferRecovery& rec, TransferStatus status)
    {
        if (player.isEmpty()) return false;
        const auto current = captureInventory(player);
        const auto target = recoveryInventoryTarget(rec, status);
        if (!current || *current != rec.before || !target) return false;
        if (status == TransferStatus::Conflict) return true;
        auto& store = player.getClass().getInventoryStore(player);
        for (const auto& [id, amount] : rec.delta)
        {
            if (!preflightNativeStack(id)) return false;
            if (amount < 0)
            {
                int available = 0;
                for (auto it = store.begin(); it != store.end(); ++it)
                    if (nativeStackKey(*it) == id && !store.isEquipped(*it))
                        available += it->getCellRef().getCount();
                if (available < -amount) return false;
            }
        }
        for (const auto& [id, amount] : rec.delta)
        {
            if (amount < 0)
            {
                int remaining = -amount;
                for (auto it = store.begin(); it != store.end() && remaining > 0;)
                {
                    const auto item = *it++;
                    if (nativeStackKey(item) == id && !store.isEquipped(item))
                        remaining -= store.remove(item, remaining, false);
                }
                if (remaining) return false;
            }
            else if (!addNativeStack(store, id, amount)) return false;
        }
        MWBase::Environment::get().getWindowManager()->inventoryUpdated(player);
        return captureInventory(player) == target;
    }

    inline bool applyTransferReceipt(const MWWorld::Ptr& player, const ClientSession::PendingTransfer& transfer)
    {
        if (player.isEmpty()) return false;
        const auto credits = settlementCredits(transfer.request, transfer.plan, transfer.status);
        if (!credits) return false;
        if (credits->empty()) return true;
        MWWorld::ContainerStore& store = player.getClass().getInventoryStore(player);
        for (const auto& [id, delta] : *credits)
        {
            const auto instance = decodeItemInstance(id);
            if (!instance || !preflightNativeStack(id)
                || store.count(ESM::RefId::stringRefId(instance->base)) > std::numeric_limits<int>::max() - delta)
                return false;
        }
        for (const auto& [id, delta] : *credits) if (!addNativeStack(store, id, delta)) return false;
        MWBase::Environment::get().getWindowManager()->inventoryUpdated(player);
        return true;
    }
}
