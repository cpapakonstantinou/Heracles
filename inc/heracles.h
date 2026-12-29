#ifndef HERACLES_H
#define HERACLES_H

#include <chrono>
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <string>

#include "pythia.h"

namespace oracle
{

	// Instructions for running a test
	template <typename T, typename E>
	struct Labor
	{
		using expectation_t = std::expected<T, E>;
		using labor_f = std::function<expectation_t(void *)>;

		uint8_t id;
		std::string name;
		labor_f labor;
		void *instructions;

		const expectation_t
		operator()()
		{
			expectation_t result = labor(instructions);

			return result;
		}

		bool
		operator==(const Labor &l) const
		{
			return id == l.id;
		}

		bool
		operator<(const Labor &l) const
		{
			return id < l.id;
		}
	};

	template <typename T, typename E>
	class Heracles
	{
	  private:
		std::map<uint8_t, Labor<T, E>> _labors; ///< The labors of Heracles
	  public:
		Heracles() = default;
		virtual ~Heracles() = default;

		bool
		add_labor(uint8_t id, const std::string &name, Labor<T, E>::labor_f labor, void *instructions = nullptr)
		{
			auto [it, inserted] = _labors.try_emplace(id,
				Labor{id, name, labor, instructions});
			return inserted;
		}

		/// \return the number of failed labors
		size_t
		perform_labors()
		{
			size_t failed = 0;
			for (auto &[id, labor] : _labors)
			{
				const auto result = labor();
				Pythia::judge(labor.name.c_str(), result);
				failed += not result.has_value();
			}
			return failed;
		}
	};

} // namespace oracle

#endif // HERACLES_H