#ifndef IOLAUS_H
#define IOLAUS_H

#include <cstdlib>
#include <expected>
#include <format>
#include <map>
#include <string>
#include <utility>

#include <likwid.h>
#include <sched.h>
#include <unistd.h>

#include "oracle.h"

namespace oracle
{
	/**
	 * \brief Heracles' companion: counts what the hardware does during a labor.
	 *
	 * Thin wrapper around LIKWID's library API. Including this header requires
	 * linking with -llikwid; nothing else in Heracles depends on it.
	 *
	 * \code
	 * Iolaus iolaus;
	 * auto m = iolaus.measure("FLOPS_DP", [&] { kernel(); });
	 * if (m) m->at_least("Vectorization ratio", 80);
	 * \endcode
	 *
	 * Groups are LIKWID performance groups; `likwid-perfctr -a` lists those of
	 * the current CPU.
	 *
	 * LIKWID's state is global, so keep one Iolaus alive at a time. Only the
	 * calling thread is counted, so the work must be single-threaded.
	 */
	class Iolaus
	{
		private:
			bool tried_ = false;
			bool ready_ = false;
			int cpu_ = -1;
			std::map<std::string, int> groups_; ///< group name -> LIKWID id

			/// Keeps the calling thread on the counted CPU, then restores it.
			struct Pin
			{
				cpu_set_t before;
				bool pinned = false;

				explicit Pin(int cpu)
				{
					if (sched_getaffinity(0, sizeof(before), &before))
						return;
					cpu_set_t only;
					CPU_ZERO(&only);
					CPU_SET(cpu, &only);
					pinned = sched_setaffinity(0, sizeof(only), &only) == 0;
				}
				~Pin()
				{
					if (pinned)
						sched_setaffinity(0, sizeof(before), &before);
				}
				Pin(const Pin&) = delete;
				Pin& operator=(const Pin&) = delete;
			};

			bool
			init()
			{
				if (tried_)
					return ready_;
				tried_ = true;
				cpu_ = sched_getcpu();
				// With the perf_event backend an unprivileged user may only
				// count their own thread. The other backends ignore this.
				setenv("LIKWID_PERF_PID", std::to_string(gettid()).c_str(), 0);
				ready_ = cpu_ >= 0 && topology_init() == 0 && perfmon_init(1, &cpu_) == 0;
				return ready_;
			}

		public:
			Iolaus() = default;
			Iolaus(const Iolaus&) = delete;
			Iolaus& operator=(const Iolaus&) = delete;

			~Iolaus()
			{
				if (not ready_)
					return;
				perfmon_finalize();
				affinity_finalize();
				topology_finalize();
			}

			/// Run \p work once and return every metric of LIKWID \p group.
			template<typename F>
			std::expected<Measurements, std::string>
			measure(const std::string& group, F&& work)
			{
				if (not init())
					return std::unexpected("LIKWID cannot access the hardware counters");

				auto it = groups_.find(group);
				if (it == groups_.end())
				{
					int added = perfmon_addEventSet(group.c_str());
					if (added < 0)
						return std::unexpected(std::format(
							"LIKWID group '{}' is not available on this machine", group));
					it = groups_.emplace(group, added).first;
				}
				const int id = it->second;

				Pin pin(cpu_);
				if (not pin.pinned)
					return std::unexpected(std::format("cannot pin to CPU {}", cpu_));
				if (perfmon_setupCounters(id) < 0 || perfmon_startCounters() < 0)
					return std::unexpected(std::format("cannot start LIKWID group '{}'", group));
				std::forward<F>(work)();
				if (perfmon_stopCounters() < 0)
					return std::unexpected(std::format("cannot stop LIKWID group '{}'", group));

				// LIKWID reports success even if a counter could not be opened,
				// and then reads it as zero. This catches a group where nothing
				// counted; if only some counters failed, LIKWID prints an ERROR.
				bool counted = false;
				for (int e = 0; e < perfmon_getNumberOfEvents(id); ++e)
					counted |= perfmon_getLastResult(id, e, 0) > 0;
				if (not counted)
					return std::unexpected(std::format("LIKWID group '{}' counted nothing", group));

				Measurements m;
				for (int i = 0; i < perfmon_getNumberOfMetrics(id); ++i)
					m.values.emplace_back(perfmon_getMetricName(id, i),
						perfmon_getLastMetric(id, i, 0));
				return m;
			}
	};
} // namespace oracle

#endif // IOLAUS_H
