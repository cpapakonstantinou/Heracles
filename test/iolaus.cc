#include <vector>

#include "heracles.h"
#include "iolaus.h"

int oracle::log_level = LOG_INFO;
bool oracle::use_syslog = false;

using namespace oracle;

using E = Measurements; // expected
using U = std::string;	// unexpected

// Not inlined, so the compiler cannot move the work out of the measured region.
[[gnu::noinline]] void
triad(std::vector<double> &a, const std::vector<double> &b, const std::vector<double> &c, double s)
{
	for (size_t i = 0; i < a.size(); ++i)
		a[i] = b[i] + s * c[i];
}

// The triad must give the right answer and be vectorized.
std::expected<E, U>
vectorized_triad(void *instructions)
{
	if (not instructions)
		return std::unexpected("empty instructions");
	auto *iolaus = static_cast<Iolaus *>(instructions);

	std::vector<double> a(4096);
	std::vector<double> b(4096, 1.0);
	std::vector<double> c(4096, 2.0);
	auto m = iolaus->measure("FLOPS_DP", [&] {
		for (int rep = 0; rep < 10000; ++rep)
			triad(a, b, c, 3.0);
	});
	if (not m)
		return m;

	for (double x : a)
		if (Divinate<double>{7.0} != x)
			return std::unexpected("wrong triad result");

	// LIKWID's ratio is packed / all floating point instructions, not FLOPs.
	if (auto ok = m->at_least("Vectorization ratio", 80); not ok)
		return std::unexpected(ok.error());
	return m;
}

int
main()
{
	Iolaus iolaus;
	Heracles<E, U> h{};
	h.add_labor(0, "vectorized_triad", &vectorized_triad, &iolaus);
	return h.perform_labors() ? 1 : 0;
}
