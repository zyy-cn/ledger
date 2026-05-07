#ifndef HANDLERS_H
#define HANDLERS_H

#include "httplib.h"
#include "sqlite3.h"

// 声明所有路由处理函数
void handle_test(const httplib::Request& req, httplib::Response& res);
void handle_get_ledgers(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_add_record(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_get_records(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_get_categories(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_set_budget(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_get_report(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_export(const httplib::Request& req, httplib::Response& res, sqlite3* db);

void handle_add_category(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_update_category(const httplib::Request& req, httplib::Response& res, sqlite3* db);
void handle_delete_category(const httplib::Request& req, httplib::Response& res, sqlite3* db);

void handle_add_ledger(const httplib::Request& req, httplib::Response& res, sqlite3* db);

#endif