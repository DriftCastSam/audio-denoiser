#include "clipclean/ops/DcRemove.hpp"

#include "../Util.hpp"

#include <numbers>

namespace clipclean {

namespace {

// y[n] = a * (y[n-1] + x[n] - x[n-1]). The previous input starts equal to the first input, so
// a DC offset present from the first sample doesn't produce a step at the edge.
template <typename In>
void onePoleHighPass(const In* x, double* y, std::size_t n, std::ptrdiff_t step, double a)
{
    if (n == 0)
        return;
    std::ptrdiff_t idx = step > 0 ? 0 : static_cast<std::ptrdiff_t>(n) - 1;
    double prevX = static_cast<double>(x[idx]);
    double prevY = 0.0;
    for (std::size_t k = 0; k < n; ++k, idx += step) {
        const auto cur = static_cast<double>(x[idx]);
        prevY = a * (prevY + cur - prevX);
        prevX = cur;
        y[idx] = prevY;
    }
}

} // namespace

OpResult DcRemoveOp::process(const AudioBuffer& in, const OpContext& ctx) const
{
    OpResult result{in, {}, false};
    if (in.empty() || in.sampleRate() <= 0.0)
        return result;

    const double a = std::exp(-2.0 * std::numbers::pi * cutoffHz / in.sampleRate());
    const std::size_t n = in.numFrames();
    std::vector<double> forward(n);
    std::vector<double> backward(n);

    for (std::size_t ch = 0; ch < in.numChannels(); ++ch) {
        if (ctx.cancelled())
            return {{}, {}, true};
        onePoleHighPass(in.channel(ch), forward.data(), n, 1, a);
        onePoleHighPass(forward.data(), backward.data(), n, -1, a);
        float* out = result.buffer.channel(ch);
        for (std::size_t i = 0; i < n; ++i)
            out[i] = static_cast<float>(backward[i]);
    }
    return result;
}

nlohmann::json DcRemoveOp::toJson() const
{
    return baseJson();
}

void DcRemoveOp::fromJson(const nlohmann::json& j)
{
    baseFromJson(j);
}

} // namespace clipclean
