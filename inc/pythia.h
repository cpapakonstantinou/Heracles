#ifndef PYTHIA_H
#define PYTHIA_H

#include "oracle.h"
#include <expected>

namespace oracle
{
	class Pythia
	{
	  public:
		template <typename T, typename E>
		static void
		judge(const char *event, const std::expected<T, E> &result)
		{
			if (result.has_value())
			{
				LOG(LOG_INFO, "[ OK ] %s: ", event);
				if constexpr (std::is_same_v<T, Measurements>)
				{
					for (const auto &[name, value] : result->values)
					{
						LOG(LOG_INFO, "         %s: %.6g", name.c_str(), value);
					}
				}
			} else
			{
				std::string reason;
				if constexpr (std::is_convertible_v<E, std::string_view>)
				{
					reason = std::string_view(result.error());
				} else
				{
					reason = "unspecified failure";
				}
				LOG(LOG_ERR, "[ FAIL ] %s: %s", event, reason.c_str());
			}
		}
	};
} // namespace oracle

#endif // PYTHIA_H