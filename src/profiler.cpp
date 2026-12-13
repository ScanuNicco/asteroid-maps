// SPDX-License-Identifier: GPL-3.0-or-later
#include "profiler.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include <dlfcn.h>
#include <semaphore.h>
#include <signal.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <thread>
#include <ucontext.h>
#include <unistd.h>
#include <unwind.h>

namespace
{
int constexpr kMaxSamples = 8192;
int constexpr kMaxDepth = 40;

struct Sample
{
  int m_thread;
  int m_depth;
  uintptr_t m_frames[kMaxDepth];
};

Sample * g_samples = nullptr;
std::atomic<int> g_count{0};
std::atomic<bool> g_running{false};
sem_t g_toggle;

_Unwind_Reason_Code OnFrame(_Unwind_Context * context, void * arg)
{
  auto & sample = *static_cast<Sample *>(arg);
  if (sample.m_depth >= kMaxDepth)
    return _URC_END_OF_STACK;
  sample.m_frames[sample.m_depth++] = _Unwind_GetIP(context);
  return _URC_NO_REASON;
}

void OnTimer(int, siginfo_t *, void * ucontext)
{
  int const i = g_count.fetch_add(1, std::memory_order_relaxed);
  if (!g_running || i >= kMaxSamples)
    return;
  auto & sample = g_samples[i];
  sample.m_thread = static_cast<int>(syscall(SYS_gettid));
  sample.m_depth = 0;
#if defined(__arm__)
  auto const & registers = static_cast<ucontext_t *>(ucontext)->uc_mcontext;
  sample.m_frames[sample.m_depth++] = registers.arm_pc;
  sample.m_frames[sample.m_depth++] = registers.arm_lr;
#endif
  _Unwind_Backtrace(&OnFrame, &sample);
}

void SetTimer(int milliseconds)
{
  itimerval value{};
  value.it_interval.tv_usec = value.it_value.tv_usec = milliseconds * 1000;
  setitimer(ITIMER_PROF, &value, nullptr);
}

void Write(char const * path)
{
  auto * file = fopen(path, "w");
  if (!file)
    return;
  Dl_info info;
  dladdr(reinterpret_cast<void *>(&InitProfiler), &info);
  fprintf(file, "base %zx\n", reinterpret_cast<size_t>(info.dli_fbase));
  int const count = std::min<int>(g_count, kMaxSamples);
  for (int i = 0; i < count; ++i)
  {
    fprintf(file, "%d", g_samples[i].m_thread);
    for (int f = 0; f < g_samples[i].m_depth; ++f)
    {
      // Names of functions in other libraries. Ours are looked up later, in the debug package.
      Dl_info frame;
      auto const address = g_samples[i].m_frames[f];
      if (dladdr(reinterpret_cast<void *>(address), &frame) && frame.dli_fbase != info.dli_fbase)
        fprintf(file, " %s!%s+%zx", frame.dli_fname, frame.dli_sname ? frame.dli_sname : "?",
                static_cast<size_t>(address - reinterpret_cast<uintptr_t>(frame.dli_fbase)));
      else
        fprintf(file, " %zx", static_cast<size_t>(address));
    }
    fprintf(file, "\n");
  }
  fclose(file);
}
}  // namespace

void InitProfiler()
{
  char const * path = getenv("MAPS_PROFILE");
  if (!path)
    return;

  g_samples = new Sample[kMaxSamples];
  sem_init(&g_toggle, 0, 0);

  // The first unwinding loads things, which isn't safe in a signal handler.
  Sample warmUp{};
  _Unwind_Backtrace(&OnFrame, &warmUp);

  struct sigaction action{};
  action.sa_sigaction = &OnTimer;
  action.sa_flags = SA_SIGINFO | SA_RESTART;
  sigaction(SIGPROF, &action, nullptr);
  signal(SIGUSR2, [](int) { sem_post(&g_toggle); });

  std::thread([path]
  {
    while (true)
    {
      while (sem_wait(&g_toggle) != 0)
        ;
      if (g_running)
      {
        SetTimer(0);
        g_running = false;
        Write(path);
        continue;
      }
      g_count = 0;
      g_running = true;
      SetTimer(5);
    }
  }).detach();
}
