#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <winsock2.h>
#include "libs/httplib.h"
#include "sqlite3/sqlite3.h"
#include "libs/nlohmann/json.hpp"
#include <iostream>
#include <string>

using json = nlohmann::json;

// 函数声明（实际实现在 handlers.cpp）
void handle_test(const httplib::Request& req, httplib::Response& res);
void handle_get_ledgers(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_add_record(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_delete_record(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_get_records(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_get_categories(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_set_budget(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_get_report(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_export(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_add_category(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_update_category(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_delete_category(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_add_ledger(const httplib::Request& req, httplib::Response& res, sqlite3* db);

sqlite3* db = nullptr;

int main() {
    int rc = sqlite3_open("family_bill.db", &db);
    if (rc) {
        std::cerr << "数据库打开失败: " << sqlite3_errmsg(db) << std::endl;
        return 1;
    }
    std::cout << "数据库连接成功" << std::endl;

    const char* createTablesSQL = 
        "CREATE TABLE IF NOT EXISTS ledger (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL);"
        "CREATE TABLE IF NOT EXISTS category (id INTEGER PRIMARY KEY AUTOINCREMENT, ledger_id INTEGER, name TEXT NOT NULL, type TEXT CHECK(type IN ('income','expense')), budget REAL DEFAULT 0, FOREIGN KEY(ledger_id) REFERENCES ledger(id));"
        "CREATE TABLE IF NOT EXISTS record (id INTEGER PRIMARY KEY AUTOINCREMENT, amount REAL NOT NULL, date TEXT NOT NULL, ledger_id INTEGER, category_id INTEGER, note TEXT, FOREIGN KEY(ledger_id) REFERENCES ledger(id), FOREIGN KEY(category_id) REFERENCES category(id));";
    char* errMsg = nullptr;
    rc = sqlite3_exec(db, createTablesSQL, nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        std::cerr << "建表错误: " << errMsg << std::endl;
        sqlite3_free(errMsg);
        sqlite3_close(db);
        return 1;
    }
    std::cout << "表结构创建成功" << std::endl;

    // 插入默认数据（账本、分类）
    sqlite3_exec(db, "INSERT OR IGNORE INTO ledger (id, name) VALUES (1, '日常家庭'), (2, '旅行2026');", nullptr, nullptr, nullptr);
    sqlite3_exec(db, "INSERT OR IGNORE INTO category (id, ledger_id, name, type) VALUES (1, 1, '餐饮', 'expense');", nullptr, nullptr, nullptr);

    httplib::Server svr;

    // CORS 支持
    svr.Options(".*", [](const httplib::Request& req, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
    });
    svr.set_pre_routing_handler([](const httplib::Request& req, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        return httplib::Server::HandlerResponse::Unhandled;
    });

    // 基础测试
    svr.Get("/test", handle_test);

    // 账本相关
    svr.Get("/api/ledgers", [&db](const auto& req, auto& res) { handle_get_ledgers(req, res, db); });
    svr.Post("/api/ledger", [&db](const auto& req, auto& res) { handle_add_ledger(req, res, db); });

    // 记录相关
    svr.Post("/api/record", [&db](const auto& req, auto& res) { handle_add_record(req, res, db); });
    svr.Get("/api/records", [&db](const auto& req, auto& res) { handle_get_records(req, res, db); });
    svr.Delete("/api/record", [&db](const auto& req, auto& res) { handle_delete_record(req, res, db); });

    // 分类相关
    svr.Get("/api/categories", [&db](const auto& req, auto& res) { handle_get_categories(req, res, db); });
    svr.Post("/api/category/budget", [&db](const auto& req, auto& res) { handle_set_budget(req, res, db); });
    svr.Post("/api/category", [&db](const auto& req, auto& res) { handle_add_category(req, res, db); });
    svr.Put("/api/category", [&db](const auto& req, auto& res) { handle_update_category(req, res, db); });
    svr.Delete("/api/category", [&db](const auto& req, auto& res) { handle_delete_category(req, res, db); });

    // 报表与导出
    svr.Get("/api/report", [&db](const auto& req, auto& res) { handle_get_report(req, res, db); });
    svr.Get("/api/export", [&db](const auto& req, auto& res) { handle_export(req, res, db); });

    std::cout << "HTTP 服务启动在 http://localhost:8080" << std::endl;
    svr.listen("0.0.0.0", 8080);

    sqlite3_close(db);
    return 0;
}