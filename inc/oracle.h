#ifndef ORACLE_H
#define ORACLE_H

#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <syslog.h>
#include <type_traits>

namespace oracle
{
	extern bool use_syslog;
	extern int log_level;

	#define LOG(PRIO, ...) 					\
		if (use_syslog)						\
		{									\
			syslog((PRIO), __VA_ARGS__);	\
		}									\
		else if ((PRIO) <= log_level)		\
		{									\
			printf(__VA_ARGS__);			\
			printf("\n");					\
		}

	namespace detail
	{
		template<typename T> struct is_complex : std::false_type {};
		template<typename T> struct is_complex<std::complex<T>> : std::true_type {};
		template<typename T> inline constexpr bool is_complex_v = is_complex<T>::value;

		template<typename T> struct real_type { using type = T; };
		template<typename T> struct real_type<std::complex<T>> { using type = T; };
		template<typename T> using real_type_t = typename real_type<T>::type;
	}

	/// \brief Tolerance interpretation for Divinate.
	enum class divination : uint8_t
	{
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
	template<typename T,
	         detail::real_type_t<T> tol = static_cast<detail::real_type_t<T>>(1e-4),
	         divination kind = divination::absolute>
	struct Divinate
	{
		using R = detail::real_type_t<T>;
		T truth;

		inline bool
		operator==(const T& meas) const
		{
			if constexpr (detail::is_complex_v<T>)
			{
				Divinate<R, tol, kind> re{truth.real()};
				Divinate<R, tol, kind> im{truth.imag()};
				return (re == meas.real()) && (im == meas.imag());
			}
			else if constexpr (kind == divination::absolute)
			{
				return std::abs(truth - meas) <= tol;
			}
			else
			{
				return std::abs(truth - meas)
					<= tol * (R{1} + std::abs(truth) + std::abs(meas));
			}
		}

		inline bool
		operator!=(const T& meas) const
		{
			return not (*this == meas);
		}
	};

} // namespace oracle

#endif //ORACLE_H
