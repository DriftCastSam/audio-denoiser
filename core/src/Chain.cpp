#include "clipclean/Chain.hpp"

#include "clipclean/ops/DcRemove.hpp"
#include "clipclean/ops/Denoise.hpp"
#include "clipclean/ops/Eq.hpp"
#include "clipclean/ops/Fade.hpp"
#include "clipclean/ops/Normalize.hpp"
#include "clipclean/ops/Trim.hpp"

#if defined(__SSE__) || defined(_M_X64)
#include <xmmintrin.h>
#define CLIPCLEAN_HAS_SSE_CSR 1
#endif

namespace clipclean {

namespace {

// Flush-to-zero and denormals-are-zero for the duration of a render. Long filter and window
// tails otherwise decay into denormals, which are very slow on x86.
class ScopedNoDenormals {
public:
#ifdef CLIPCLEAN_HAS_SSE_CSR
    ScopedNoDenormals() : saved_(_mm_getcsr()) { _mm_setcsr(saved_ | 0x8040u); }
    ~ScopedNoDenormals() { _mm_setcsr(saved_); }

private:
    unsigned int saved_;
#endif
};

AudioBuffer difference(const AudioBuffer& in, const AudioBuffer& out)
{
    AudioBuffer removed(in.numChannels(), in.numFrames(), in.sampleRate());
    for (std::size_t ch = 0; ch < in.numChannels(); ++ch)
        for (std::size_t i = 0; i < in.numFrames(); ++i)
            removed.channel(ch)[i] = in.channel(ch)[i] - out.channel(ch)[i];
    return removed;
}

} // namespace

Chain::Chain(const Chain& other)
{
    ops.reserve(other.ops.size());
    for (const auto& op : other.ops)
        ops.push_back(op->clone());
}

Chain& Chain::operator=(const Chain& other)
{
    if (this != &other) {
        Chain copy(other);
        ops = std::move(copy.ops);
    }
    return *this;
}

RenderResult Chain::render(const AudioBuffer& original, const RenderOptions& options,
                           const std::atomic<bool>* cancel) const
{
    const ScopedNoDenormals noDenormals;

    RenderResult result;
    const AudioBuffer* current = &original;
    bool timingChanged = false;

    for (std::size_t i = 0; i < ops.size(); ++i) {
        const Op& op = *ops[i];
        if (!op.enabled())
            continue;

        const OpContext ctx{cancel, !timingChanged};
        OpResult opResult = op.process(*current, ctx);
        if (opResult.cancelled || ctx.cancelled()) {
            result.cancelled = true;
            return result;
        }
        for (auto& message : opResult.warnings)
            result.warnings.push_back({i, op.typeId(), std::move(message)});
        if (!opResult.report.is_null())
            result.reports.push_back({i, op.typeId(), std::move(opResult.report)});
        if (options.removedOf == i) {
            if (opResult.buffer.numFrames() == current->numFrames())
                result.removed = difference(*current, opResult.buffer);
            else
                result.warnings.push_back(
                    {i, op.typeId(),
                     "Removed audio isn't available for an op that changes length"});
        }

        result.buffer = std::move(opResult.buffer);
        current = &result.buffer;
        timingChanged = timingChanged || op.changesTiming();
    }

    if (options.removedOf && !result.removed && *options.removedOf < ops.size()) {
        const auto& op = *ops[*options.removedOf];
        result.warnings.push_back({*options.removedOf, op.typeId(),
                                   op.enabled() ? "Removed audio isn't available for this op"
                                                : "Op is disabled, it removes nothing"});
    }
    if (current == &original)
        result.buffer = original;
    return result;
}

Chain defaultChain()
{
    Chain chain;
    chain.ops.push_back(std::make_unique<DcRemoveOp>());

    auto denoise = std::make_unique<DenoiseOp>();
    denoise->setEnabled(false);
    chain.ops.push_back(std::move(denoise));

    chain.ops.push_back(std::make_unique<EqOp>());

    auto trim = std::make_unique<TrimOp>();
    trim->setEnabled(false);
    chain.ops.push_back(std::move(trim));

    auto normalize = std::make_unique<NormalizeOp>();
    normalize->setEnabled(false);
    chain.ops.push_back(std::move(normalize));

    chain.ops.push_back(std::make_unique<FadeOp>());
    return chain;
}

} // namespace clipclean
