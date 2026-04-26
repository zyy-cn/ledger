#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <winsock2.h>
#include "libs/httplib.h"
#include "sqlite3/sqlite3.h"
#include "libs/nlohmann/json.hpp"
#include <iostream>
#include <string>

using json = nlohmann::json;

sqlite3* db = nullptr;

int main() {
    // 打开数据库
    int rc = sqlite3_open("family_bill.db", &db);
    if (rc) {
        std::cerr << "数据库打开失败: " << sqlite3_errmsg(db) << std::endl;
        return 1;
    }
    std::cout << "数据库连接成功" << std::endl;

    // 建表
    const char* createTablesSQL =
        "CREATE TABLE IF NOT EXISTS ledger ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  name TEXT NOT NULL);"
        "CREATE TABLE IF NOT EXISTS category ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  ledger_id INTEGER,"
        "  name TEXT NOT NULL,"
        "  type TEXT CHECK(type IN ('income','expense')),"
        "  budget REAL DEFAULT 0,"
        "  FOREIGN KEY(ledger_id) REFERENCES ledger(id));"
        "CREATE TABLE IF NOT EXISTS record ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  amount REAL NOT NULL,"
        "  date TEXT NOT NULL,"
        "  ledger_id INTEGER,"
        "  category_id INTEGER,"
        "  note TEXT,"
        "  FOREIGN KEY(ledger_id) REFERENCES ledger(id),"
        "  FOREIGN KEY(category_id) REFERENCES category(id));";

    char* errMsg = nullptr;
    rc = sqlite3_exec(db, createTablesSQL, nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        std::cerr << "建表错误: " << errMsg << std::endl;
        sqlite3_free(errMsg);
        sqlite3_close(db);
        return 1;
    }
    std::cout << "表结构创建成功" << std::endl;

    // 插入测试账本
    sqlite3_exec(db, "INSERT OR IGNORE INTO ledger (id, name) VALUES (1, '日常家庭'), (2, '旅行2026');", nullptr, nullptr, nullptr);

    httplib::Server svr;

    // 测试接口
    svr.Get("/test", [](const httplib::Request& req, httplib::Response& res) {
        res.set_content("后端服务正常，SQLite已就绪", "text/plain; charset=utf-8");
    });

    // 获取账本列表（JSON）
    svr.Get("/api/ledgers", [&](const httplib::Request& req, httplib::Response& res) {
        json ledgers = json::array();
        const char* sql = "SELECT id, name FROM ledger";
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                json ledger;
                ledger["id"] = sqlite3_column_int(stmt, 0);
                ledger["name"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
                ledgers.push_back(ledger);
            }
            sqlite3_finalize(stmt);
            res.set_content(ledgers.dump(), "application/json");
        } else {
            res.status = 500;
            res.set_content("{\"error\":\"Database error\"}", "application/json");
        }
    });

    std::cout << "HTTP 服务启动在 http://localhost:8080" << std::endl;
    svr.listen("0.0.0.0", 8080);

    sqlite3_close(db);
    return 0;
}