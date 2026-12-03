#pragma once
#include <cstdint>
#include <limits>

class Wallet {
public:
    std::int64_t GetBalance() const { return balance; }
    bool Add(std::int64_t amount) {
        if (amount <= 0 || amount > (std::numeric_limits<std::int64_t>::max)() - balance) return false;
        balance += amount;
        return true;
    }

private:
    std::int64_t balance = 0;
};
