#include "core/keys.h"

namespace {

struct Binding {
    char c;
    Action action;
};

constexpr Binding LAPTOP[] = {
    {'c', Action::ChordPage}, {'a', Action::Arp},    {'s', Action::Strum},
    {'d', Action::Note},      {'z', Action::Shift},  {'x', Action::Loop},
    {']', Action::Up},        {'[', Action::Down},   {'\n', Action::Enter},
    {'\r', Action::Enter},    {' ', Action::Stop},
};

// Space stays available from the laptop keyboard, since Enter does more than
// stop on some pages.
constexpr Binding NUMPAD[] = {
    {'\t', Action::ChordPage}, {'/', Action::Arp},    {'*', Action::Strum},
    {'\x7f', Action::Note},    {'0', Action::Shift},  {'.', Action::Loop},
    {'-', Action::Up},         {'+', Action::Down},   {'\n', Action::Enter},
    {'\r', Action::Enter},     {' ', Action::Stop},
};

constexpr KeyPress number(int n) {
    return {Action::Number, n};
}

constexpr KeyPress key(Action action) {
    return {action, 0};
}

// The switches, row by row. The last one has no action.
constexpr KeyPress SWITCHES[NUM_KEYS] = {
    key(Action::ChordPage), key(Action::Arp),  key(Action::Strum), key(Action::Note),
    number(7),              number(8),         number(9),          key(Action::Up),
    number(4),              number(5),         number(6),          key(Action::Down),
    number(1),              number(2),         number(3),          key(Action::Enter),
    key(Action::Shift),     key(Action::Loop), key(Action::Stop),  key(Action::None),
};

template <int N>
KeyPress find(const Binding (&bindings)[N], int c) {
    for (const Binding& binding : bindings) {
        if (binding.c == c) {
            return {binding.action, 0};
        }
    }
    return {};
}

}  // namespace

KeyPress action_for_key(int key) {
    return key >= 0 && key < NUM_KEYS ? SWITCHES[key] : KeyPress{};
}

KeyPress action_for(Layout layout, int c) {
    if (c >= '1' && c <= '9') {
        return {Action::Number, c - '0'};
    }
    return layout == Layout::Laptop ? find(LAPTOP, c) : find(NUMPAD, c);
}
