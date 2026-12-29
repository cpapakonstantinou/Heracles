#ifndef ORACLE_H
#define ORACLE_H

#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <format>
#include <iostream>
#include <string>
#include <string_view>
#include <syslog.h>
#include <type_traits>
#include <utility>
#include <vector>

namespace oracle
{
	extern bool use_syslog;
	extern int log_level;

#define LOG(PRIO, ...)               \
	if (use_syslog)                  \
	{                                \
		syslog((PRIO), __VA_ARGS__); \
	} else if ((PRIO) <= log_level)  \
	{                                \
		printf(__VA_ARGS__);         \
		printf("\n");                \
	}

	namespace detail
	{
		template <typename T>
		struct is_complex : std::false_type
		{
		};
		template <typename T>
		struct is_complex<std::complex<T>> : std::true_type
		{
		};
		template <typename T>
		inline constexpr bool is_complex_v = is_complex<T>::value;

		template <typename T>
		struct real_type
		{
			using type = T;
		};
		template <typename T>
		struct real_type<std::complex<T>>
		{
			using type = T;
		};
		template <typename T>
		using real_type_t = typename real_type<T>::type;
	} // namespace detail

	/// \brief Tolerance interpretation for Divinate.
	enum class divination : uint8_t {
		absolute, ///< |truth - meas| <= tol
		relative  ///< |truth - meas| <= tol * (1 + |truth| + |meas|)
	};

	/**
	 * \brief Fuzzy-equality oracle.
	 *
	 * \tparam T    value type (real scalar or std::complex)
	 * \tparam tol  numeric tolerance (in units of T's underlying real type)
	 * \tparam kind absolute or relative interpretation of \p tol
	 *
	 * For complex T the comparison is component-wise -- the real and
	 * imaginary parts must each satisfy the tolerance independently.
	 */
	template <typename T,
		detail::real_type_t<T> tol = static_cast<detail::real_type_t<T>>(1e-4),
		divination kind = divination::absolute>
	struct Divinate
	{
		using R = detail::real_type_t<T>;
		T truth;

		inline bool
		operator==(const T &meas) const
		{
			if constexpr (detail::is_complex_v<T>)
			{
				Divinate<R, tol, kind> re{truth.real()};
				Divinate<R, tol, kind> im{truth.imag()};
				return (re == meas.real()) && (im == meas.imag());
			} else if constexpr (kind == divination::absolute)
			{
				return std::abs(truth - meas) <= tol;
			} else
			{
				return std::abs(truth - meas) <= tol * (R{1} + std::abs(truth) + std::abs(meas));
			}
		}

		inline bool
		operator!=(const T &meas) const
		{
			return not(*this == meas);
		}
	};

	/**
	 * \brief Named numbers recorded while performing a labor.
	 *
	 * Use as the expected type of a labor (Labor<Measurements, E>) and Pythia
	 * prints them next to the verdict.
	 */
	struct Measurements
	{
		std::vector<std::pair<std::string, double>> values;

		/// Look up by name. The unit may be left out: "DP" finds "DP [MFLOP/s]".
		std::expected<std::pair<std::string, double>, std::string>
		find(std::string_view name) const
		{
			for (const auto &v : values)
				if (v.first == name || v.first.substr(0, v.first.find(" [")) == name)
					return v;
			return std::unexpected(std::format("no measurement named '{}'", name));
		}

		// Both bounds are written so that NaN fails.
		std::expected<void, std::string>
		at_least(std::string_view name, double bound) const
		{
			auto v = find(name);
			if (not v)
				return std::unexpected(v.error());
			if (not(v->second >= bound))
				return std::unexpected(std::format("{} is {:.6g}, expected at least {:.6g}",
					v->first, v->second, bound));
			return {};
		}

		std::expected<void, std::string>
		at_most(std::string_view name, double bound) const
		{
			auto v = find(name);
			if (not v)
				return std::unexpected(v.error());
			if (not(v->second <= bound))
				return std::unexpected(std::format("{} is {:.6g}, expected at most {:.6g}",
					v->first, v->second, bound));
			return {};
		}
	};

} // namespace oracle

#endif // ORACLE_H
