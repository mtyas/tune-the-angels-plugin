#include "WorkerPool.h"

#if defined(_WIN32)
 #define NOMINMAX
 #include <windows.h>
#endif

namespace tta
{
WorkerPool::WorkerPool (int helpers)
{
    for (int i = 0; i < helpers; ++i)
        threads.emplace_back ([this] { workerLoop(); });
}

WorkerPool::~WorkerPool()
{
    quit = true;
    wake.release ((std::ptrdiff_t) threads.size());
    for (auto& t : threads)
        t.join();
}

bool WorkerPool::grabAndRun() noexcept
{
    const int i = next.fetch_add (1, std::memory_order_acq_rel);
    if (i >= count.load (std::memory_order_acquire))
        return false;
    job.load (std::memory_order_acquire) (context.load (std::memory_order_acquire), i);
    done.fetch_add (1, std::memory_order_acq_rel);
    return true;
}

void WorkerPool::workerLoop()
{
#if defined(_WIN32)
    SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
#endif
    while (true)
    {
        wake.acquire();
        if (quit.load())
            return;
        while (grabAndRun())
        {
        }
    }
}

void WorkerPool::run (Job j, void* ctx, int n, bool parallel) noexcept
{
    if (n <= 0)
        return;
    if (! parallel || threads.empty() || n == 1)
    {
        for (int i = 0; i < n; ++i)
            j (ctx, i);
        return;
    }

    job.store (j, std::memory_order_release);
    context.store (ctx, std::memory_order_release);
    done.store (0, std::memory_order_release);
    count.store (n, std::memory_order_release);
    next.store (0, std::memory_order_release);

    const int helpers = std::min ((int) threads.size(), n - 1);
    wake.release (helpers);

    while (grabAndRun())
    {
    }
    // the last angels finish on the helpers: spin briefly, they are at most one job behind
    while (done.load (std::memory_order_acquire) < n)
        std::this_thread::yield();
    count.store (0, std::memory_order_release);
}
} // namespace tta
