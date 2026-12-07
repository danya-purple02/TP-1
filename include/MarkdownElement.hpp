#pragma once

#include <string>
#include <vector>
#include <variant>

struct Header
{
    unsigned int level;
    std::string content;
};

struct Paragraph
{
    std::string content;
};

struct OrderedListItem
{
    unsigned int number;
    std::string content;
};

struct OrderedList
{
    std::vector<OrderedListItem> items;
    bool validNumbering = true;
};

using MarkdownElement = std::variant<Header, Paragraph, OrderedList>;
