#include "clipclean/Serialization.hpp"

#include <nlohmann/json.hpp>

namespace clipclean {

namespace {

// An op type this build doesn't know. It passes audio through and keeps its JSON so that
// saving the chain doesn't lose it.
class UnknownOp final : public Op {
public:
    explicit UnknownOp(nlohmann::json j) : json_(std::move(j))
    {
        setEnabled(json_.value("enabled", true));
    }

    std::string typeId() const override { return json_.at("type").get<std::string>(); }

    OpResult process(const AudioBuffer& in, const OpContext&) const override
    {
        return {in, {"Unknown op type '" + typeId() + "' passed through"}, false};
    }

    nlohmann::json toJson() const override
    {
        auto j = json_;
        j["enabled"] = enabled();
        return j;
    }

    void fromJson(const nlohmann::json& j) override { json_ = j; }
    std::unique_ptr<Op> clone() const override { return std::make_unique<UnknownOp>(*this); }

private:
    nlohmann::json json_;
};

} // namespace

nlohmann::json chainToJson(const Chain& chain, Regions regions)
{
    auto ops = nlohmann::json::array();
    for (const auto& op : chain.ops) {
        auto j = op->toJson();
        if (regions == Regions::omit)
            for (const char* key : {"noise_regions", "keep_regions", "regions"})
                j.erase(key);
        ops.push_back(std::move(j));
    }
    return {{"format", chainFormat}, {"version", chainFormatVersion}, {"ops", ops}};
}

std::string serializeChain(const Chain& chain, Regions regions)
{
    return chainToJson(chain, regions).dump(2);
}

ChainParseResult chainFromJson(const nlohmann::json& j)
{
    ChainParseResult result;
    try {
        if (!j.is_object() || j.value("format", "") != chainFormat) {
            result.error = "Not a ClipClean chain (missing \"format\": \"clipclean-chain\")";
            return result;
        }
        const int version = j.value("version", 0);
        if (version < 1) {
            result.error = "Missing or invalid chain version";
            return result;
        }
        if (version > chainFormatVersion) {
            result.error = "Chain was saved by a newer version of ClipClean";
            return result;
        }

        Chain chain;
        for (const auto& jop : j.value("ops", nlohmann::json::array())) {
            const auto type = jop.at("type").get<std::string>();
            auto op = createOp(type);
            if (op) {
                op->fromJson(jop);
            } else {
                op = std::make_unique<UnknownOp>(jop);
                result.warnings.push_back("Unknown op type '" + type + "' kept as is");
            }
            chain.ops.push_back(std::move(op));
        }
        result.chain = std::move(chain);
    } catch (const nlohmann::json::exception& e) {
        result.chain.reset();
        result.error = std::string("Invalid chain: ") + e.what();
    }
    return result;
}

ChainParseResult parseChain(std::string_view text)
{
    const auto j = nlohmann::json::parse(text, nullptr, false);
    if (j.is_discarded()) {
        ChainParseResult result;
        result.error = "Chain file is not valid JSON";
        return result;
    }
    return chainFromJson(j);
}

} // namespace clipclean
