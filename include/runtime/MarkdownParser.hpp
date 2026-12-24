#pragma once

#include "common/MarkdownElement.hpp"

#include <string>
#include <vector>
#include <regex>

class MarkdownParser
{
public:
    MarkdownParser();

    [[nodiscard]]
    std::vector<MarkdownElement> parse(const std::vector<std::string>& lines) const;

private:
    const std::regex headerPattern;
    const std::regex orderedListPattern;
    const std::regex emptyLinePattern;

    const std::regex fenceOpeningPattern;
    const std::regex fenceClosingPattern;

    const std::regex unsupportedPattern;
    const std::regex horizontalRulePattern;
};
