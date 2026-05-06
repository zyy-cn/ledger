# 家庭账单助手 API 接口文档

## 基础信息
- 基础URL：`http://localhost:8080/api`
- 所有请求返回 JSON 格式，字符编码 UTF-8
- 错误响应格式：`{"error": "错误信息"}`

## 账本管理

### 获取所有账本
- URL：`GET /ledgers`
- 响应：`[{"id": 1, "name": "日常"}, {"id": 2, "name": "旅行"}]`

### 新建账本
- URL：`POST /ledgers`
- 请求体：`{"name": "账本名称"}`
- 响应：`{"id": 3}`

## 收支记录

### 获取当前账本的记录列表
- URL：`GET /records?ledger_id={ledgerId}`
- 响应：`[{"id": 1, "amount": 48.00, "date": "2026-04-28", "category_name": "餐饮", "category_id": 1}]`

### 添加记录
- URL：`POST /records`
- 请求体：`{"ledger_id": 1, "category_id": 1, "amount": 48.00, "date": "2026-04-28"}`
- 响应：`{"id": 123}`

### 删除记录
- URL：`DELETE /records/{id}`
- 响应：`{"success": true}`

## 分类管理

### 获取当前账本的分类列表
- URL：`GET /categories?ledger_id={ledgerId}`
- 响应：`[{"id": 1, "name": "餐饮", "type": "expense", "budget": 1000}, ...]`

### 新建分类
- URL：`POST /categories`
- 请求体：`{"ledger_id": 1, "name": "医疗", "type": "expense", "budget": 500}`
- 响应：`{"id": 5}`

## 报表

### 获取月度收支汇总及分类占比
- URL：`GET /report?ledger_id={ledgerId}&month=2026-05`
- 响应：
```json
{
  "total_income": 5000.00,
  "total_expense": 3200.00,
  "balance": 1800.00,
  "breakdown": [
    {"category_name": "餐饮", "total": 1200.50},
    {"category_name": "购物", "total": 800.00}
  ]
}