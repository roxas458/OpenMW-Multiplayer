#pragma once
#include <components/openmw-mp/GlobalSync.hpp>
#include <mutex>
#include <optional>
#include <string_view>

namespace mwmp
{
    // Lua can run in a worker. It sees only an immutable copy of the server
    // checkpoint; native mutations are consumed on the engine thread.
    class ScriptSyncBridge
    {
    public:
        struct View
        {
            bool ready = false, owner = false;
            GlobalCheckpoint checkpoint;
        };
        struct Change
        {
            std::string id;
            SharedGlobalValue expected, desired;
            std::uint64_t revision;
        };
        void reset()
        {
            std::lock_guard lock(mMutex);
            mView = {}; mChange.reset();
        }
        void publish(bool ready, bool owner, const GlobalCheckpoint& checkpoint)
        {
            std::lock_guard lock(mMutex);
            if (!ready || !owner || checkpoint != mView.checkpoint) mChange.reset();
            mView = {ready, ready && owner, ready ? checkpoint : GlobalCheckpoint{}};
        }
        View view() const
        {
            std::lock_guard lock(mMutex);
            return mView;
        }
        bool request(std::string id, double expected, double desired,
            std::optional<std::string_view> expectedRevision = std::nullopt)
        {
            std::lock_guard lock(mMutex);
            if (!mView.ready || !mView.owner || mChange || !modSharedGlobal(id)) return false;
            // Compare the revision under the same lock as the value and queue.
            // Decimal strings preserve all 64 bits when passed through Lua numbers.
            if (expectedRevision && *expectedRevision != std::to_string(mView.checkpoint.revision)) return false;
            const auto found = mView.checkpoint.values.find(id);
            if (found == mView.checkpoint.values.end() || found->second.value != expected || expected == desired) return false;
            const SharedGlobalValue target{found->second.type, desired};
            if (!validSharedGlobal(id, target) || (eventGlobal(id) && desired != expected + 1.0)) return false;
            mChange = Change{std::move(id), found->second, target, mView.checkpoint.revision};
            return true;
        }
        std::optional<Change> take(const GlobalCheckpoint& checkpoint, bool owner)
        {
            std::lock_guard lock(mMutex);
            auto result = std::move(mChange);
            mChange.reset();
            if (!owner || !result || result->revision != checkpoint.revision
                || !checkpoint.values.contains(result->id) || checkpoint.values.at(result->id) != result->expected)
                return std::nullopt;
            return result;
        }
    private:
        mutable std::mutex mMutex;
        View mView;
        std::optional<Change> mChange;
    };
    inline ScriptSyncBridge scriptSyncBridge;
}
