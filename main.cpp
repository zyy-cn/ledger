#define _WIN32_WINNT 0x0A00   // 启用 Windows 10 及更高版本的 API
#include <windows.h>
#include <winsock2.h>
#include "libs/httplib.h"
#include "sqlite3/sqlite3.h"
#include <iostream>
#include <string>

// 这个函数用来把查询结果拼成字符串（先测试用）
static int selectCallback(void* data, int argc, char** argv, char** colName) {
    std::string* result = (std::string*)data;
    for (int i = 0; i < argc; i++) {
        if (argv[i]) {
            result->append(colName[i]);
            result->append(": ");
            result->append(argv[i]);
            result->append("\n");
        }
    }
    result->append("\n");
    return 0;
}

int main() {
    // 1. 打开数据库（如果不存在会自动创建）
    sqlite3* db;
    int rc = sqlite3_open("family_bill.db", &db);
    if (rc) {
        std::cerr << "打开数据库失败: " << sqlite3_errmsg(db) << std::endl;
        return 1;
    }
    std::cout << "数据库连接成功" << std::endl;

    // 2. 建表（三个表：账本、分类、记录）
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

    // 3. 插入两条测试账本（如果账本表为空）
    const char* insertLedgers = 
        "INSERT OR IGNORE INTO ledger (id, name) VALUES (1, '日常家庭'), (2, '旅行2026');";
    rc = sqlite3_exec(db, insertLedgers, nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        // 可能已有数据，忽略错误
        sqlite3_free(errMsg);
    }

    // 4. 启动 HTTP 服务器
    httplib::Server svr;

    // 测试接口1: 查看服务器是否运行
    svr.Get("/test", [](const httplib::Request& req, httplib::Response& res) {
        res.set_content("后端服务正常，SQLite已就绪", "text/plain; charset=utf-8");
    });

    // 测试接口2: 返回账本列表（纯文本格式）
    svr.Get("/api/ledgers", [&db](const httplib::Request& req, httplib::Response& res) {
        std::string result;
        char* err = nullptr;
        int rc = sqlite3_exec(db, "SELECT id, name FROM ledger", selectCallback, &result, &err);
        if (rc != SQLITE_OK) {
            res.status = 500;
            res.set_content(err, "text/plain");
            sqlite3_free(err);
        } else {
            res.set_content(result, "text/plain; charset=utf-8");
        }
    });

    std::cout << "HTTP 服务启动在 http://localhost:8080" << std::endl;
    svr.listen("0.0.0.0", 8080);

    // 5. 关闭数据库连接
    sqlite3_close(db);
    return 0;
}