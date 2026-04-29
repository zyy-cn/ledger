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

    sqlite3_exec(db, "INSERT OR IGNORE INTO ledger (id, name) VALUES (1, '日常家庭'), (2, '旅行2026');", nullptr, nullptr, nullptr);
    sqlite3_exec(db, "INSERT OR IGNORE INTO category (id, ledger_id, name, type) VALUES (1, 1, '餐饮', 'expense');", nullptr, nullptr, nullptr);

    httplib::Server svr;

    // CORS
    svr.Options(".*", [](const httplib::Request& req, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
    });
    svr.set_pre_routing_handler([](const httplib::Request& req, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        return httplib::Server::HandlerResponse::Unhandled;
    });

    svr.Get("/test", [](const httplib::Request& req, httplib::Response& res) {
        res.set_content("后端服务正常，SQLite已就绪", "text/plain; charset=utf-8");
    });

    svr.Get("/api/ledgers", [&db](const httplib::Request& req, httplib::Response& res) {
        json ledgers = json::array();
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, "SELECT id, name FROM ledger", -1, &stmt, nullptr) == SQLITE_OK) {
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

    svr.Post("/api/record", [&db](const httplib::Request& req, httplib::Response& res) {
        try {
            json body = json::parse(req.body);
            double amount = body["amount"];
            std::string date = body["date"];
            int ledger_id = body["ledger_id"];
            int category_id = body["category_id"];
            std::string note = body.value("note", "");
            const char* sql = "INSERT INTO record (amount, date, ledger_id, category_id, note) VALUES (?, ?, ?, ?, ?);";
            sqlite3_stmt* stmt;
            if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
                res.status = 500;
                res.set_content("{\"error\":\"SQL prepare failed\"}", "application/json");
                return;
            }
            sqlite3_bind_double(stmt, 1, amount);
            sqlite3_bind_text(stmt, 2, date.c_str(), -1, SQLITE_STATIC);
            sqlite3_bind_int(stmt, 3, ledger_id);
            sqlite3_bind_int(stmt, 4, category_id);
            sqlite3_bind_text(stmt, 5, note.c_str(), -1, SQLITE_STATIC);
            if (sqlite3_step(stmt) == SQLITE_DONE) {
                json resp = {{"success", true}, {"message", "记录添加成功"}};
                res.set_content(resp.dump(), "application/json");
            } else {
                res.status = 500;
                res.set_content("{\"error\":\"Insert failed\"}", "application/json");
            }
            sqlite3_finalize(stmt);
        } catch (const std::exception& e) {
            res.status = 400;
            res.set_content("{\"error\":\"Invalid JSON\"}", "application/json");
        }
    });


    // ========== 关键：获取记录列表接口 ==========
    svr.Get("/api/records", [&db](const httplib::Request& req, httplib::Response& res) {
        std::string ledger_id = req.get_param_value("ledger_id");
        if (ledger_id.empty()) {
            res.status = 400;
            res.set_content("{\"error\":\"Missing ledger_id\"}", "application/json");
            return;
        }
        json records = json::array();
        const char* sql = "SELECT r.id, r.amount, r.date, r.note, c.name as category_name "
                          "FROM record r JOIN category c ON r.category_id = c.id "
                          "WHERE r.ledger_id = ? ORDER BY r.date DESC";
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, std::stoi(ledger_id));
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                json rec;
                rec["id"] = sqlite3_column_int(stmt, 0);
                rec["amount"] = sqlite3_column_double(stmt, 1);
                rec["date"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
                const char* note_text = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
                rec["note"] = note_text ? note_text : "";
                rec["category_name"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
                records.push_back(rec);
            }
            sqlite3_finalize(stmt);
            res.set_content(records.dump(), "application/json");
        } else {
            res.status = 500;
            res.set_content("{\"error\":\"Database error\"}", "application/json");
        }
    });


    // 获取分类列表 (GET /api/categories?ledger_id=1)
    svr.Get("/api/categories", [&db](const httplib::Request& req, httplib::Response& res) {
        std::string ledger_id = req.get_param_value("ledger_id");
        if (ledger_id.empty()) {
            res.status = 400;
            res.set_content("{\"error\":\"Missing ledger_id\"}", "application/json");
            return;
        }
        json categories = json::array();
        const char* sql = "SELECT id, name, type, budget FROM category WHERE ledger_id = ?";
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, std::stoi(ledger_id));
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                json cat;
                cat["id"] = sqlite3_column_int(stmt, 0);
                cat["name"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
                cat["type"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
                cat["budget"] = sqlite3_column_double(stmt, 3);
                categories.push_back(cat);
            }
            sqlite3_finalize(stmt);
            res.set_content(categories.dump(), "application/json");
        } else {
            res.status = 500;
            res.set_content("{\"error\":\"Database error\"}", "application/json");
        }
    });


    // 设置分类预算 (POST /api/category/budget)
    svr.Post("/api/category/budget", [&db](const httplib::Request& req, httplib::Response& res) {
        try {
            json body = json::parse(req.body);
            int category_id = body["category_id"];
            double budget = body["budget"];
            const char* sql = "UPDATE category SET budget = ? WHERE id = ?";
            sqlite3_stmt* stmt;
            if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
                sqlite3_bind_double(stmt, 1, budget);
                sqlite3_bind_int(stmt, 2, category_id);
                if (sqlite3_step(stmt) == SQLITE_DONE) {
                    json resp = {{"success", true}, {"message", "预算更新成功"}};
                    res.set_content(resp.dump(), "application/json");
                } else {
                    res.status = 500;
                    res.set_content("{\"error\":\"Update failed\"}", "application/json");
                }
                sqlite3_finalize(stmt);
            } else {
                res.status = 500;
                res.set_content("{\"error\":\"SQL prepare failed\"}", "application/json");
            }
        } catch (const std::exception& e) {
            res.status = 400;
            res.set_content("{\"error\":\"Invalid JSON\"}", "application/json");
        }
    });


    // 设置分类预算 (POST /api/category/budget)
    svr.Post("/api/category/budget", [&db](const httplib::Request& req, httplib::Response& res) {
        try {
            json body = json::parse(req.body);
            int category_id = body["category_id"];
            double budget = body["budget"];

            const char* sql = "UPDATE category SET budget = ? WHERE id = ?";
            sqlite3_stmt* stmt;
            if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
                res.status = 500;
                res.set_content("{\"error\":\"SQL prepare failed\"}", "application/json");
                return;
            }
            sqlite3_bind_double(stmt, 1, budget);
            sqlite3_bind_int(stmt, 2, category_id);
            int rc = sqlite3_step(stmt);
            sqlite3_finalize(stmt);

            if (rc == SQLITE_DONE) {
                json resp = {{"success", true}, {"message", "预算更新成功"}};
                res.set_content(resp.dump(), "application/json");
            } else {
                res.status = 500;
                res.set_content("{\"error\":\"Update failed\"}", "application/json");
            }
        } catch (const std::exception& e) {
            res.status = 400;
            res.set_content("{\"error\":\"Invalid JSON\"}", "application/json");
        }
    });

    // 月度报表接口 (GET /api/report?ledger_id=1&month=2026-04)
    svr.Get("/api/report", [&db](const httplib::Request& req, httplib::Response& res) {
        std::string ledger_id = req.get_param_value("ledger_id");
        std::string month = req.get_param_value("month");
        if (ledger_id.empty() || month.empty()) {
            res.status = 400;
            res.set_content("{\"error\":\"Missing ledger_id or month\"}", "application/json");
            return;
        }

        // 构建日期范围：month + "-01" 到 month + "-31"（SQLite 比较字符串即可，因为日期格式为 YYYY-MM-DD）
        std::string start_date = month + "-01";
        std::string end_date = month + "-31";

        // 1. 查询总支出、总收入
        sqlite3_stmt* stmt;
        double total_expense = 0.0, total_income = 0.0;
        const char* sql_total = "SELECT SUM(amount) FROM record WHERE ledger_id = ? AND date BETWEEN ? AND ?";
        if (sqlite3_prepare_v2(db, sql_total, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, std::stoi(ledger_id));
            sqlite3_bind_text(stmt, 2, start_date.c_str(), -1, SQLITE_STATIC);
            sqlite3_bind_text(stmt, 3, end_date.c_str(), -1, SQLITE_STATIC);
            if (sqlite3_step(stmt) == SQLITE_ROW) {
                total_expense = sqlite3_column_double(stmt, 0); // 注意：这个 sum 不分收入支出，需要区分
            }
            sqlite3_finalize(stmt);
        }
        // 更严谨的：分别统计支出和收入
        const char* sql_expense = "SELECT SUM(amount) FROM record r JOIN category c ON r.category_id = c.id WHERE r.ledger_id = ? AND c.type = 'expense' AND r.date BETWEEN ? AND ?";
        const char* sql_income = "SELECT SUM(amount) FROM record r JOIN category c ON r.category_id = c.id WHERE r.ledger_id = ? AND c.type = 'income' AND r.date BETWEEN ? AND ?";
        if (sqlite3_prepare_v2(db, sql_expense, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, std::stoi(ledger_id));
            sqlite3_bind_text(stmt, 2, start_date.c_str(), -1, SQLITE_STATIC);
            sqlite3_bind_text(stmt, 3, end_date.c_str(), -1, SQLITE_STATIC);
            if (sqlite3_step(stmt) == SQLITE_ROW) total_expense = sqlite3_column_double(stmt, 0);
            sqlite3_finalize(stmt);
        }
        if (sqlite3_prepare_v2(db, sql_income, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, std::stoi(ledger_id));
            sqlite3_bind_text(stmt, 2, start_date.c_str(), -1, SQLITE_STATIC);
            sqlite3_bind_text(stmt, 3, end_date.c_str(), -1, SQLITE_STATIC);
            if (sqlite3_step(stmt) == SQLITE_ROW) total_income = sqlite3_column_double(stmt, 0);
            sqlite3_finalize(stmt);
        }

        // 2. 查询各分类支出金额及占比
        const char* sql_cat_expense = "SELECT c.name, SUM(r.amount) as amount FROM record r JOIN category c ON r.category_id = c.id WHERE r.ledger_id = ? AND c.type = 'expense' AND r.date BETWEEN ? AND ? GROUP BY c.id";
        json categories_expense = json::array();
        if (sqlite3_prepare_v2(db, sql_cat_expense, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, std::stoi(ledger_id));
            sqlite3_bind_text(stmt, 2, start_date.c_str(), -1, SQLITE_STATIC);
            sqlite3_bind_text(stmt, 3, end_date.c_str(), -1, SQLITE_STATIC);
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                json cat;
                cat["name"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
                double amount = sqlite3_column_double(stmt, 1);
                cat["amount"] = amount;
                cat["percentage"] = total_expense > 0 ? (amount / total_expense) * 100 : 0;
                categories_expense.push_back(cat);
            }
            sqlite3_finalize(stmt);
        }

        json resp;
        resp["total_income"] = total_income;
        resp["total_expense"] = total_expense;
        resp["net"] = total_income - total_expense;
        resp["categories"] = categories_expense;

        res.set_content(resp.dump(), "application/json");
    });

    std::cout << "HTTP 服务启动在 http://localhost:8080" << std::endl;
    svr.listen("0.0.0.0", 8080);

    sqlite3_close(db);
    return 0;
}