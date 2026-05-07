#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <winsock2.h>

#include "handlers.h"
#include "libs/nlohmann/json.hpp"
#include <iostream>
#include <string>

using json = nlohmann::json;

void handle_test(const httplib::Request& req, httplib::Response& res) {
    res.set_content("后端服务正常，SQLite已就绪", "text/plain; charset=utf-8");
}

void handle_get_ledgers(const httplib::Request& req, httplib::Response& res, sqlite3* db) {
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
}

void handle_add_record(const httplib::Request& req, httplib::Response& res, sqlite3* db) {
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
}

void handle_get_records(const httplib::Request& req, httplib::Response& res, sqlite3* db) {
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
}

void handle_get_categories(const httplib::Request& req, httplib::Response& res, sqlite3* db) {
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
}

void handle_set_budget(const httplib::Request& req, httplib::Response& res, sqlite3* db) {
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
}

void handle_get_report(const httplib::Request& req, httplib::Response& res, sqlite3* db) {
    std::string ledger_id = req.get_param_value("ledger_id");
    std::string month = req.get_param_value("month");
    if (ledger_id.empty() || month.empty()) {
        res.status = 400;
        res.set_content("{\"error\":\"Missing ledger_id or month\"}", "application/json");
        return;
    }

    std::string start_date = month + "-01";
    std::string end_date = month + "-31";

    sqlite3_stmt* stmt;
    double total_expense = 0.0, total_income = 0.0;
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

    const char* sql_cat = "SELECT c.name, SUM(r.amount) as amount FROM record r JOIN category c ON r.category_id = c.id WHERE r.ledger_id = ? AND c.type = 'expense' AND r.date BETWEEN ? AND ? GROUP BY c.id";
    json categories_expense = json::array();
    if (sqlite3_prepare_v2(db, sql_cat, -1, &stmt, nullptr) == SQLITE_OK) {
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
}

void handle_export(const httplib::Request& req, httplib::Response& res, sqlite3* db) {
    std::string ledger_id = req.get_param_value("ledger_id");
    if (ledger_id.empty()) {
        res.status = 400;
        res.set_content("{\"error\":\"Missing ledger_id\"}", "application/json");
        return;
    }

    const char* sql = "SELECT r.id, r.amount, c.name, r.date, r.note "
                      "FROM record r JOIN category c ON r.category_id = c.id "
                      "WHERE r.ledger_id = ? ORDER BY r.date DESC";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        res.status = 500;
        res.set_content("{\"error\":\"Database error\"}", "application/json");
        return;
    }
    sqlite3_bind_int(stmt, 1, std::stoi(ledger_id));

    std::string csv = "序号,金额,分类,日期,备注\n";
    int index = 1;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        double amount = sqlite3_column_double(stmt, 1);
        const char* cat_name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        const char* date = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        const char* note = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        if (!note) note = "";
        csv += std::to_string(index++) + ",";
        csv += std::to_string(amount) + ",";
        csv += std::string(cat_name) + ",";
        csv += std::string(date) + ",";
        csv += std::string(note) + "\n";
    }
    sqlite3_finalize(stmt);

    res.set_header("Content-Type", "text/csv; charset=utf-8");
    res.set_header("Content-Disposition", "attachment; filename=\"export.csv\"");
    res.set_content(csv, "text/csv");
}

// 添加分类
void handle_add_category(const httplib::Request& req, httplib::Response& res, sqlite3* db) {
    try {
        json body = json::parse(req.body);
        int ledger_id = body["ledger_id"];
        std::string name = body["name"];
        std::string type = body["type"];
        double budget = body.value("budget", 0.0);

        const char* sql = "INSERT INTO category (ledger_id, name, type, budget) VALUES (?, ?, ?, ?)";
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            res.status = 500;
            res.set_content("{\"error\":\"SQL prepare failed\"}", "application/json");
            return;
        }
        sqlite3_bind_int(stmt, 1, ledger_id);
        sqlite3_bind_text(stmt, 2, name.c_str(), -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 3, type.c_str(), -1, SQLITE_STATIC);
        sqlite3_bind_double(stmt, 4, budget);
        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        if (rc == SQLITE_DONE) {
            json resp = {{"success", true}, {"message", "分类添加成功"}};
            res.set_content(resp.dump(), "application/json");
        } else {
            res.status = 500;
            res.set_content("{\"error\":\"Insert failed\"}", "application/json");
        }
    } catch (const std::exception& e) {
        res.status = 400;
        res.set_content("{\"error\":\"Invalid JSON\"}", "application/json");
    }
}

// 修改分类
void handle_update_category(const httplib::Request& req, httplib::Response& res, sqlite3* db) {
    try {
        json body = json::parse(req.body);
        int category_id = body["id"];
        std::string name = body["name"];
        std::string type = body["type"];
        double budget = body.value("budget", 0.0);

        const char* sql = "UPDATE category SET name = ?, type = ?, budget = ? WHERE id = ?";
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            res.status = 500;
            res.set_content("{\"error\":\"SQL prepare failed\"}", "application/json");
            return;
        }
        sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 2, type.c_str(), -1, SQLITE_STATIC);
        sqlite3_bind_double(stmt, 3, budget);
        sqlite3_bind_int(stmt, 4, category_id);
        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        if (rc == SQLITE_DONE) {
            json resp = {{"success", true}, {"message", "分类修改成功"}};
            res.set_content(resp.dump(), "application/json");
        } else {
            res.status = 500;
            res.set_content("{\"error\":\"Update failed\"}", "application/json");
        }
    } catch (const std::exception& e) {
        res.status = 400;
        res.set_content("{\"error\":\"Invalid JSON\"}", "application/json");
    }
}

// 删除分类
void handle_delete_category(const httplib::Request& req, httplib::Response& res, sqlite3* db) {
    std::string id_str = req.get_param_value("id");
    if (id_str.empty()) {
        res.status = 400;
        res.set_content("{\"error\":\"Missing category id\"}", "application/json");
        return;
    }
    int id = std::stoi(id_str);
    const char* sql = "DELETE FROM category WHERE id = ?";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        res.status = 500;
        res.set_content("{\"error\":\"SQL prepare failed\"}", "application/json");
        return;
    }
    sqlite3_bind_int(stmt, 1, id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc == SQLITE_DONE) {
        json resp = {{"success", true}, {"message", "分类删除成功"}};
        res.set_content(resp.dump(), "application/json");
    } else {
        res.status = 500;
        res.set_content("{\"error\":\"Delete failed\"}", "application/json");
    }
}
void handle_add_ledger(const httplib::Request& req, httplib::Response& res, sqlite3* db) {
    try {
        json body = json::parse(req.body);
        std::string name = body["name"];
        if (name.empty()) {
            res.status = 400;
            res.set_content("{\"error\":\"Missing name\"}", "application/json");
            return;
        }

        const char* sql = "INSERT INTO ledger (name) VALUES (?)";
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            res.status = 500;
            res.set_content("{\"error\":\"SQL prepare failed\"}", "application/json");
            return;
        }
        sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_STATIC);
        int rc = sqlite3_step(stmt);
        int new_id = sqlite3_last_insert_rowid(db);
        sqlite3_finalize(stmt);

        if (rc == SQLITE_DONE) {
            json resp = {{"success", true}, {"message", "账本创建成功"}, {"id", new_id}};
            res.set_content(resp.dump(), "application/json");
        } else {
            res.status = 500;
            res.set_content("{\"error\":\"Insert failed\"}", "application/json");
        }
    } catch (const std::exception& e) {
        res.status = 400;
        res.set_content("{\"error\":\"Invalid JSON\"}", "application/json");
    }
}
// 删除记录
void handle_delete_record(const httplib::Request& req, httplib::Response& res, sqlite3* db) {
    std::string id_str = req.get_param_value("id");
    if (id_str.empty()) {
        res.status = 400;
        res.set_content("{\"error\":\"Missing record id\"}", "application/json");
        return;
    }
    int id = std::stoi(id_str);
    const char* sql = "DELETE FROM record WHERE id = ?";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        res.status = 500;
        res.set_content("{\"error\":\"SQL prepare failed\"}", "application/json");
        return;
    }
    sqlite3_bind_int(stmt, 1, id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc == SQLITE_DONE) {
        json resp = {{"success", true}, {"message", "记录删除成功"}};
        res.set_content(resp.dump(), "application/json");
    } else {
        res.status = 500;
        res.set_content("{\"error\":\"Delete failed\"}", "application/json");
    }
}