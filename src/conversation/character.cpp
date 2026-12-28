#include "retronomicon/conversation/character.h"

#include <iostream>

namespace retronomicon::conversation {

const Portrait* Character::findPortrait(const std::string& expression) const {
    const std::string fallback = "default";
    const auto found = portraits.find(expression.empty() ? fallback : expression);
    if (found != portraits.end()) return &found->second;

    const auto standard = portraits.find(fallback);
    const bool hasDefault = standard != portraits.end();
    std::cerr << "[Character] '" << id << "' has no '" << (expression.empty() ? fallback : expression)
              << "' portrait" << (hasDefault ? ", using 'default'" : "") << '\n';
    return hasDefault ? &standard->second : nullptr;
}

} // namespace retronomicon::conversation
