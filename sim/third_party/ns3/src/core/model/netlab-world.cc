/*
 * NETLAB ADDITION - not part of ns-3.46. See netlab-world.h and sim/third_party/ns3/PROVENANCE.md.
 * GPL-2.0-only.
 */
#include "netlab-world.h"

#include "nstime.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>

namespace ns3
{
namespace host
{

namespace
{
thread_local World* t_world = nullptr;
thread_local int t_dispatch = 0;
std::atomic<int> g_dispatching{0};
} // namespace

World::World() = default;

World::~World() = default;

World&
CurrentWorld()
{
    if (t_world != nullptr)
    {
        return *t_world;
    }
    if (g_dispatching.load(std::memory_order_acquire) > 0)
    {
        std::fprintf(stderr,
                     "ns-3 (netlab): ns-3 state used on a thread with no world selected while a "
                     "hosted ns-3 event is executing; every call into a hosted ns-3 must run "
                     "inside netlab::ns3host::World::Scope\n");
        std::abort();
    }
    // The process's own world: made on first use, which may be during static initialisation,
    // and never destroyed (other static destructors may still reach it).
    static World* process = new World();
    return *process;
}

bool
HasWorld()
{
    return t_world != nullptr;
}

World*
SelectWorld(World* w)
{
    World* old = t_world;
    t_world = w;
    return old;
}

void
EnterDispatch()
{
    ++t_dispatch;
    g_dispatching.fetch_add(1, std::memory_order_acq_rel);
}

void
LeaveDispatch()
{
    --t_dispatch;
    g_dispatching.fetch_sub(1, std::memory_order_acq_rel);
}

void
AssertSetup(const char* what)
{
    if (t_dispatch > 0 || g_dispatching.load(std::memory_order_acquire) > 0)
    {
        std::fprintf(stderr,
                     "ns-3 (netlab): %s while a hosted ns-3 event is executing: this state is "
                     "shared by every world and must be complete before any of them runs "
                     "(sim/docs/ns3host.md, \"Shared state\")\n",
                     what);
        std::abort();
    }
}

void
PrepareProcess()
{
    AssertSetup("host::PrepareProcess");
    Time::ClearMarkedTimes();
}

} // namespace host
} // namespace ns3
