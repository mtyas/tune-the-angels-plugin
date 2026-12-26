// Renders the four angels in parallel. The audio thread takes part in the work, so with no
// helper threads (or multicore off) everything still runs, just serially.
#pragma once

#include <algorithm>
#include <atomic>
#include <functional>
#include <semaphore>
#include <thread>
#include <vector>

namespace tta
{
class WorkerPool
{
public:
    using Job = void (*) (void* context, int index);

    explicit WorkerPool (int helpers);
    ~WorkerPool();

    int helperCount() const noexcept { return (int) threads.size(); }
    /** Wake-ups no helper has taken yet: never more than there are helpers */
    int pendingWakes() const noexcept { return pending.load(); }

    /** Runs job(context, 0..count-1) and returns when all are done. Real-time safe. */
    void run (Job job, void* context, int count, bool parallel) noexcept;

private:
    void workerLoop();
    bool grabAndRun() noexcept;

    std::vector<std::thread> threads;
    std::counting_semaphore<64> wake { 0 };
    std::atomic<int> pending { 0 };
    std::atomic<bool> quit { false };

    std::atomic<Job> job { nullptr };
    std::atomic<void*> context { nullptr };
    std::atomic<int> count { 0 }, next { 0 }, done { 0 };
};
} // namespace tta
