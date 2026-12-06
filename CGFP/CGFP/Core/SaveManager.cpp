#include "Core/SaveManager.h"

#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>

namespace {
const char* kSaveDirectory = "save";

bool ValidSlot(int slot) { return slot >= 1 && slot <= SaveManager::kSlotCount; }

std::string Trim(const std::string& text) {
    const size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

// 문자열 밖에 있는 # 부터 줄 끝까지 지운다
std::string StripComment(const std::string& line) {
    bool inString = false;
    for (size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (inString && c == '\\') { ++i; continue; }
        if (c == '"') inString = !inString;
        else if (c == '#' && !inString) return line.substr(0, i);
    }
    return line;
}

std::string Quote(const std::string& text) {
    std::string out = "\"";
    for (char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        if (c == '\n') { out += "\\n"; continue; }
        out += c;
    }
    return out + "\"";
}

bool Unquote(const std::string& value, std::string& out) {
    if (value.size() < 2 || value.front() != '"' || value.back() != '"') return false;
    out.clear();
    for (size_t i = 1; i + 1 < value.size(); ++i) {
        char c = value[i];
        if (c == '\\' && i + 2 < value.size()) {
            c = value[++i];
            if (c == 'n') c = '\n';
            else if (c == 't') c = '\t';
        }
        out += c;
    }
    return true;
}

// 아주 작은 TOML 읽기: [표] 머리와 key = 값(정수·true/false·"문자열")만 다룬다. 키는 "표.키"로 모은다
bool ParseToml(std::istream& in, std::map<std::string, std::string>& values, const std::string& path) {
    std::string line, table;
    int lineNumber = 0;
    while (std::getline(in, line)) {
        ++lineNumber;
        if (lineNumber == 1 && line.rfind("\xEF\xBB\xBF", 0) == 0) line.erase(0, 3); // UTF-8 BOM
        line = Trim(StripComment(line));
        if (line.empty()) continue;
        if (line.front() == '[') {
            if (line.back() != ']') {
                std::cerr << "[SaveManager] " << path << ":" << lineNumber << " 표 이름이 ]로 끝나지 않습니다.\n";
                return false;
            }
            table = Trim(line.substr(1, line.size() - 2));
            continue;
        }
        const size_t equals = line.find('=');
        if (equals == std::string::npos) {
            std::cerr << "[SaveManager] " << path << ":" << lineNumber << " key = 값 형식이 아닙니다.\n";
            return false;
        }
        const std::string key = Trim(line.substr(0, equals));
        values[table.empty() ? key : table + "." + key] = Trim(line.substr(equals + 1));
    }
    return true;
}

bool ReadInt(const std::map<std::string, std::string>& values, const std::string& key, int& out) {
    const auto it = values.find(key);
    if (it == values.end()) return false;
    std::string digits;
    for (char c : it->second) if (c != '_') digits += c; // TOML은 1_000 같은 밑줄을 허용한다
    char* end = nullptr;
    const long value = std::strtol(digits.c_str(), &end, 10);
    if (digits.empty() || *end != '\0') return false;
    out = static_cast<int>(value);
    return true;
}

bool ReadBool(const std::map<std::string, std::string>& values, const std::string& key, bool& out) {
    const auto it = values.find(key);
    if (it == values.end()) return false;
    if (it->second == "true") out = true;
    else if (it->second == "false") out = false;
    else return false;
    return true;
}

bool ReadInt64(const std::map<std::string, std::string>& values, const std::string& key, std::int64_t& out) {
    const auto it = values.find(key);
    if (it == values.end()) return false;
    std::string digits;
    for (char c : it->second) if (c != '_') digits += c;
    char* end = nullptr;
    const long long value = std::strtoll(digits.c_str(), &end, 10);
    if (digits.empty() || *end != '\0') return false;
    out = value;
    return true;
}

bool ReadString(const std::map<std::string, std::string>& values, const std::string& key, std::string& out) {
    const auto it = values.find(key);
    return it != values.end() && Unquote(it->second, out);
}

std::string NowText() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &now);
    char text[32];
    std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M", &local);
    return text;
}
} // namespace

namespace SaveManager {

std::string SlotPath(int slot) {
    return std::string(kSaveDirectory) + "/slot" + std::to_string(slot) + ".toml";
}

bool Exists(int slot) {
    std::error_code error;
    return ValidSlot(slot) && std::filesystem::is_regular_file(SlotPath(slot), error);
}

bool Load(int slot, SaveData& out) {
    out = SaveData{};
    if (!Exists(slot)) return false;
    const std::string path = SlotPath(slot);
    std::ifstream file(path, std::ios::binary);
    std::map<std::string, std::string> values;
    if (!file || !ParseToml(file, values, path)) return false;
    ReadInt(values, "progress.day", out.day);
    ReadInt(values, "progress.money", out.money);
    ReadBool(values, "progress.intro_seen", out.introSeen);
    ReadBool(values, "unlocks.cola", out.colaUnlocked);
    ReadBool(values, "unlocks.fries", out.friesUnlocked);
    ReadBool(values, "unlocks.coral_fries", out.coralFriesUnlocked);
    ReadBool(values, "unlocks.pretty_burger", out.prettyBurgerUnlocked);
    ReadBool(values, "resume.in_progress", out.inProgress);
    ReadString(values, "resume.clock", out.resumeClock);
    ReadInt64(values, "resume.money", out.resumeMoney);
    ReadBool(values, "clear.cleared", out.cleared);
    ReadInt64(values, "clear.sales", out.clearSales);
    ReadInt64(values, "clear.quota", out.clearQuota);
    ReadString(values, "meta.saved_at", out.savedAt);
    if (out.day < 1) out.day = 1;
    return true;
}

bool Save(int slot, SaveData& data) {
    if (!ValidSlot(slot)) return false;
    std::error_code error;
    std::filesystem::create_directories(kSaveDirectory, error);
    data.savedAt = NowText();

    std::ostringstream text;
    text << "# 집게리아 세이브 파일 (슬롯 " << slot << ")\n"
         << "# 게임이 저장할 때마다 다시 쓴다.\n\n"
         << "[progress]\n"
         << "day = " << data.day << "\n"
         << "money = " << data.money << "\n"
         << "intro_seen = " << (data.introSeen ? "true" : "false") << "\n\n"
         << "[unlocks]\n"
         << "cola = " << (data.colaUnlocked ? "true" : "false") << "\n"
         << "fries = " << (data.friesUnlocked ? "true" : "false") << "\n"
         << "coral_fries = " << (data.coralFriesUnlocked ? "true" : "false") << "\n"
         << "pretty_burger = " << (data.prettyBurgerUnlocked ? "true" : "false") << "\n\n";
    if (data.inProgress)
        text << "[resume]\n"
             << "in_progress = true\n"
             << "clock = " << Quote(data.resumeClock) << "\n"
             << "money = " << data.resumeMoney << "\n\n";
    if (data.cleared)
        text << "[clear]\n"
             << "cleared = true\n"
             << "sales = " << data.clearSales << "\n"
             << "quota = " << data.clearQuota << "\n\n";
    text << "[meta]\n"
         << "saved_at = " << Quote(data.savedAt) << "\n";

    // 임시 파일에 다 쓴 뒤 바꿔 넣어서, 쓰다가 꺼져도 이전 세이브가 깨지지 않게 한다
    const std::string path = SlotPath(slot);
    const std::string temp = path + ".tmp";
    {
        std::ofstream file(temp, std::ios::binary | std::ios::trunc);
        if (!file) {
            std::cerr << "[SaveManager] " << temp << " 파일을 만들지 못했습니다.\n";
            return false;
        }
        file << text.str();
        if (!file) return false;
    }
    std::filesystem::rename(temp, path, error);
    if (error) {
        std::cerr << "[SaveManager] " << path << " 저장 실패: " << error.message() << "\n";
        return false;
    }
    return true;
}

bool Delete(int slot) {
    if (!ValidSlot(slot)) return false;
    DeleteState(slot);
    std::error_code error;
    return std::filesystem::remove(SlotPath(slot), error);
}

std::string StatePath(int slot) {
    return std::string(kSaveDirectory) + "/slot" + std::to_string(slot) + ".state";
}

bool DeleteState(int slot) {
    if (!ValidSlot(slot)) return false;
    std::error_code error;
    return std::filesystem::remove(StatePath(slot), error);
}

} // namespace SaveManager
