#pragma once
#include <cstdint>
#include <limits>
#include <string>

class Wallet {
public:
    std::int64_t GetBalance() const { return balance; }
    bool Add(std::int64_t amount) {
        if (amount <= 0 || amount > (std::numeric_limits<std::int64_t>::max)() - balance) return false;
        balance += amount;
        return true;
    }

    static std::string FormatAmount(std::int64_t balance) {
        std::string amount = std::to_string(balance);
        const int firstDigit = balance < 0 ? 1 : 0;
        for (int i = static_cast<int>(amount.size()) - 3; i > firstDigit; i -= 3)
            amount.insert(static_cast<size_t>(i), 1, ',');
        return '$' + amount;
    }

private:
    std::int64_t balance = 0;
};
