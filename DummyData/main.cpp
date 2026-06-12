#include <iostream>
#include <fstream>
#include <filesystem>
#include <string>
#include <vector>
#include <map>
#include <windows.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;
namespace fs = std::filesystem;

// ──────────────────────────────────────────────────────────────────────────────
// Data structures (mirrors DataPersistence model)
// ──────────────────────────────────────────────────────────────────────────────

struct SampleData {
    std::string id;
    std::string name;
    double      avgProductionTime;
    double      yield;
    int         stock;
    int         reservedQty;
};

struct OrderData {
    std::string id;
    std::string sampleId;
    std::string customerName;
    int         quantity;
    std::string status;   // RESERVED | CONFIRMED | PRODUCING | RELEASE | REJECTED
    std::string createdAt;
};

// ──────────────────────────────────────────────────────────────────────────────
// Dummy data definitions
// reservedQty = sum of CONFIRMED orders per sample
// PRODUCING orders have qty > sample.stock at approval time
// ──────────────────────────────────────────────────────────────────────────────

static std::vector<SampleData> makeSamples() {
    return {
        { "S-001", "실리콘 웨이퍼-8인치",    120.0, 0.92, 150, 45 },
        { "S-002", "실리콘 웨이퍼-12인치",   180.0, 0.88,  80, 12 },
        { "S-003", "GaAs 에피택셜 기판",     240.0, 0.75,  50, 10 },
        { "S-004", "SiC 파워 웨이퍼",        300.0, 0.70,  10,  0 },
        { "S-005", "질화갈륨(GaN) 기판",     360.0, 0.65,   5,  0 },
        { "S-006", "MOSFET 테스트 칩",        90.0, 0.95, 200, 30 },
        { "S-007", "CMOS 이미지 센서",       150.0, 0.90, 100, 15 },
        { "S-008", "RF MEMS 소자",           420.0, 0.60,   3,  0 },
        { "S-009", "파워 IC 시료",           200.0, 0.82,  60,  8 },
        { "S-010", "광소자(LED) 기판",       110.0, 0.93, 120, 10 },
    };
}

static std::vector<OrderData> makeOrders() {
    return {
        // ── RELEASE (출고 완료) ──────────────────────────────────────────────
        { "ORD-20260501-0001", "S-001", "ABC 연구소",          10, "RELEASE",  "2026-05-01T09:15:00" },
        { "ORD-20260510-0001", "S-002", "XYZ 팹리스",           5, "RELEASE",  "2026-05-10T10:30:00" },
        { "ORD-20260515-0001", "S-003", "서울대 연구실",         8, "RELEASE",  "2026-05-15T13:00:00" },
        { "ORD-20260520-0001", "S-006", "카이스트 반도체연구소",20, "RELEASE",  "2026-05-20T11:20:00" },
        { "ORD-20260525-0001", "S-001", "삼성전자 R&D",         15, "RELEASE",  "2026-05-25T14:45:00" },
        { "ORD-20260528-0001", "S-007", "LG이노텍",             12, "RELEASE",  "2026-05-28T09:00:00" },
        { "ORD-20260601-0001", "S-004", "현대자동차 연구소",     6, "RELEASE",  "2026-06-01T10:10:00" },
        { "ORD-20260603-0001", "S-010", "포항공과대학교",        25, "RELEASE",  "2026-06-03T15:30:00" },
        { "ORD-20260605-0001", "S-009", "SK하이닉스",           10, "RELEASE",  "2026-06-05T08:50:00" },
        { "ORD-20260607-0001", "S-002", "인텔코리아",            8, "RELEASE",  "2026-06-07T11:40:00" },

        // ── REJECTED (거절) ──────────────────────────────────────────────────
        { "ORD-20260520-0002", "S-005", "해외 연구기관",        100, "REJECTED", "2026-05-20T14:00:00" },
        { "ORD-20260601-0002", "S-008", "미등록 업체",           50, "REJECTED", "2026-06-01T16:30:00" },
        { "ORD-20260608-0001", "S-004", "중소기업 A",            30, "REJECTED", "2026-06-08T09:00:00" },

        // ── CONFIRMED (출고 대기) ────────────────────────────────────────────
        // S-001 reservedQty: 20 + 25 = 45
        { "ORD-20260609-0001", "S-001", "연세대 나노연구실",     20, "CONFIRMED","2026-06-09T09:00:00" },
        { "ORD-20260609-0002", "S-006", "고려대 전자연구소",     30, "CONFIRMED","2026-06-09T11:00:00" },
        { "ORD-20260610-0001", "S-007", "서울대 반도체연구소",   15, "CONFIRMED","2026-06-10T10:00:00" },
        { "ORD-20260610-0002", "S-010", "부산대 연구실",         10, "CONFIRMED","2026-06-10T14:00:00" },
        { "ORD-20260611-0001", "S-002", "TSMC코리아",            12, "CONFIRMED","2026-06-11T09:30:00" },
        { "ORD-20260611-0002", "S-009", "삼성SDI",                8, "CONFIRMED","2026-06-11T11:00:00" },
        { "ORD-20260611-0003", "S-001", "LG전자 연구소",         25, "CONFIRMED","2026-06-11T13:00:00" },
        { "ORD-20260612-0001", "S-003", "한국전자통신연구원",    10, "CONFIRMED","2026-06-12T09:00:00" },

        // ── PRODUCING (생산 중, qty > stock at approval) ─────────────────────
        { "ORD-20260610-0003", "S-005", "ETRI",                  15, "PRODUCING","2026-06-10T16:00:00" },
        { "ORD-20260611-0004", "S-008", "광운대 연구실",         10, "PRODUCING","2026-06-11T14:00:00" },
        { "ORD-20260611-0005", "S-004", "삼성전기",              25, "PRODUCING","2026-06-11T15:30:00" },
        { "ORD-20260612-0002", "S-005", "포스텍",                12, "PRODUCING","2026-06-12T10:00:00" },

        // ── RESERVED (승인 대기) ─────────────────────────────────────────────
        { "ORD-20260612-0003", "S-001", "한국과학기술원",        30, "RESERVED", "2026-06-12T10:30:00" },
        { "ORD-20260612-0004", "S-006", "삼성전자 화성캠퍼스",   50, "RESERVED", "2026-06-12T11:00:00" },
        { "ORD-20260612-0005", "S-007", "LG전자 연구소",         20, "RESERVED", "2026-06-12T11:30:00" },
        { "ORD-20260612-0006", "S-003", "세종대 반도체연구실",    8, "RESERVED", "2026-06-12T12:00:00" },
        { "ORD-20260612-0007", "S-010", "연세대 광전자연구실",   15, "RESERVED", "2026-06-12T12:30:00" },
    };
}

// ──────────────────────────────────────────────────────────────────────────────
// Helpers
// ──────────────────────────────────────────────────────────────────────────────

static bool writeJson(const fs::path& path, const json& j) {
    std::ofstream ofs(path, std::ios::out | std::ios::trunc);
    if (!ofs) return false;
    ofs << j.dump(2);
    return true;
}

static void printSeparator() {
    std::cout << "─────────────────────────────────────────────────\n";
}

// ──────────────────────────────────────────────────────────────────────────────
// Generation
// ──────────────────────────────────────────────────────────────────────────────

static void generate(const std::string& outDir) {
    fs::path dataDir = fs::path(outDir);

    if (!fs::exists(dataDir)) {
        std::error_code ec;
        fs::create_directories(dataDir, ec);
        if (ec) {
            std::cout << "[오류] 디렉토리 생성 실패: " << ec.message() << "\n";
            return;
        }
    }

    auto samples = makeSamples();
    auto orders  = makeOrders();

    // Build samples JSON
    json samplesJson;
    samplesJson["samples"] = json::array();
    for (const auto& s : samples) {
        samplesJson["samples"].push_back({
            { "id",                s.id               },
            { "name",              s.name             },
            { "avgProductionTime", s.avgProductionTime },
            { "yield",             s.yield            },
            { "stock",             s.stock            },
            { "reservedQty",       s.reservedQty      },
        });
    }

    // Build orders JSON
    json ordersJson;
    ordersJson["orders"] = json::array();
    for (const auto& o : orders) {
        ordersJson["orders"].push_back({
            { "id",           o.id           },
            { "sampleId",     o.sampleId     },
            { "customerName", o.customerName },
            { "quantity",     o.quantity     },
            { "status",       o.status       },
            { "createdAt",    o.createdAt    },
        });
    }

    fs::path samplesPath = dataDir / "samples.json";
    fs::path ordersPath  = dataDir / "orders.json";

    bool samplesOk = writeJson(samplesPath, samplesJson);
    bool ordersOk  = writeJson(ordersPath,  ordersJson);

    // ── Summary ──────────────────────────────────────────────────────────────
    std::cout << "\n[생성 결과]\n";
    std::cout << "  samples.json : " << (samplesOk ? "성공" : "실패")
              << "  →  " << fs::absolute(samplesPath).string() << "\n";
    std::cout << "  orders.json  : " << (ordersOk  ? "성공" : "실패")
              << "  →  " << fs::absolute(ordersPath).string()  << "\n";

    // Status breakdown
    std::map<std::string, int> statusCount;
    for (const auto& o : orders) statusCount[o.status]++;

    std::cout << "\n[주문 현황 요약]\n";
    for (const std::string& s : { "RESERVED","CONFIRMED","PRODUCING","RELEASE","REJECTED" }) {
        auto it = statusCount.find(s);
        std::cout << "  " << std::left << std::setw(12) << s
                  << ": " << (it != statusCount.end() ? it->second : 0) << " 건\n";
    }
    std::cout << "  " << std::left << std::setw(12) << "합계"
              << ": " << orders.size() << " 건\n";

    // Sample inventory
    std::cout << "\n[시료 재고 현황]\n";
    std::cout << "  " << std::left
              << std::setw(8)  << "ID"
              << std::setw(26) << "시료명"
              << std::setw(8)  << "재고"
              << std::setw(8)  << "예약"
              << "가용\n";
    printSeparator();
    for (const auto& s : samples) {
        std::cout << "  " << std::left
                  << std::setw(8)  << s.id
                  << std::setw(26) << s.name
                  << std::setw(8)  << s.stock
                  << std::setw(8)  << s.reservedQty
                  << (s.stock - s.reservedQty) << "\n";
    }
}

// ──────────────────────────────────────────────────────────────────────────────
// Main menu
// ──────────────────────────────────────────────────────────────────────────────

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    std::string outDir = "data";

    while (true) {
        std::cout << "\n=================================================\n";
        std::cout << "       S-Semi  Dummy Data Generator\n";
        std::cout << "=================================================\n";
        std::cout << "  출력 경로 : " << outDir << "\n";
        printSeparator();
        std::cout << "  1. 더미 데이터 생성 (시료 10개 / 주문 30건)\n";
        std::cout << "  2. 출력 경로 변경\n";
        std::cout << "  0. 종료\n";
        printSeparator();
        std::cout << "선택 >> ";

        std::string line;
        std::getline(std::cin, line);
        if (!line.empty() && line.back() == '\r') line.pop_back();

        if (line == "1") {
            generate(outDir);
        } else if (line == "2") {
            std::cout << "새 출력 경로 입력: ";
            std::getline(std::cin, line);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) outDir = line;
        } else if (line == "0") {
            std::cout << "종료합니다.\n";
            break;
        } else {
            std::cout << "잘못된 입력입니다.\n";
        }
    }

    return 0;
}
