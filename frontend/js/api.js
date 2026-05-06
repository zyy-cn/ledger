// API 基础地址（后端启动后修改）
const API_BASE = 'http://localhost:8080/api';
const USE_MOCK = true;   // 模拟模式，对接后端时改为 false

// ========== 多账本模拟数据 ==========
let mockData = {
    ledgers: [
        { id: 1, name: '日常账本' },
        { id: 2, name: '旅行账本' }
    ],
    records: {
        1: [
            { id: 101, date: '2026-05-01', category_name: '餐饮', amount: 48.00, category_id: 1 },
            { id: 102, date: '2026-05-02', category_name: '购物', amount: 199.00, category_id: 2 }
        ],
        2: []
    }
};

let nextRecordId = { 1: 103, 2: 1 };

function getRecordsByLedger(ledgerId) {
    if (!mockData.records[ledgerId]) mockData.records[ledgerId] = [];
    return mockData.records[ledgerId];
}

function saveRecords(ledgerId, records) {
    mockData.records[ledgerId] = records;
}

function getNextRecordId(ledgerId) {
    if (!nextRecordId[ledgerId]) nextRecordId[ledgerId] = 1;
    return nextRecordId[ledgerId]++;
}

function getCategoryNameById(catId) {
    const map = { 1: '餐饮', 2: '购物', 3: '交通', 4: '娱乐', 5: '工资' };
    return map[catId] || '其他';
}

// ========== 导出的 API 函数 ==========
export async function getLedgers() {
    if (USE_MOCK) return [...mockData.ledgers];
    const res = await fetch(`${API_BASE}/ledgers`);
    return res.json();
}

export async function createLedger(name) {
    if (USE_MOCK) {
        const newId = mockData.ledgers.length + 1;
        mockData.ledgers.push({ id: newId, name });
        mockData.records[newId] = [];
        nextRecordId[newId] = 1;
        return { id: newId };
    }
    const res = await fetch(`${API_BASE}/ledgers`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ name })
    });
    return res.json();
}

export async function getRecords(ledgerId) {
    if (USE_MOCK) return [...getRecordsByLedger(ledgerId)];
    const res = await fetch(`${API_BASE}/records?ledger_id=${ledgerId}`);
    return res.json();
}

export async function addRecord(ledgerId, categoryId, amount, date) {
    if (USE_MOCK) {
        const records = getRecordsByLedger(ledgerId);
        const newRecord = {
            id: getNextRecordId(ledgerId),
            date: date,
            category_id: categoryId,
            category_name: getCategoryNameById(categoryId),
            amount: amount
        };
        records.unshift(newRecord);
        saveRecords(ledgerId, records);
        return { id: newRecord.id };
    }
    const res = await fetch(`${API_BASE}/records`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ ledger_id: ledgerId, category_id: categoryId, amount, date })
    });
    return res.json();
}

export async function deleteRecord(recordId) {
    if (USE_MOCK) {
        for (let lid in mockData.records) {
            const records = mockData.records[lid];
            const newRecords = records.filter(r => r.id != recordId);
            if (newRecords.length !== records.length) {
                saveRecords(parseInt(lid), newRecords);
                return { success: true };
            }
        }
        return { success: false };
    }
    const res = await fetch(`${API_BASE}/records/${recordId}`, { method: 'DELETE' });
    return res.json();
}

export async function getCategories(ledgerId) {
    if (USE_MOCK) {
        return [
            { id: 1, name: '餐饮', type: 'expense', budget: 1000 },
            { id: 2, name: '购物', type: 'expense', budget: 500 },
            { id: 3, name: '交通', type: 'expense', budget: 300 },
            { id: 4, name: '娱乐', type: 'expense', budget: 400 },
            { id: 5, name: '工资', type: 'income', budget: 0 }
        ];
    }
    const res = await fetch(`${API_BASE}/categories?ledger_id=${ledgerId}`);
    return res.json();
}

export async function getReport(ledgerId, month) {
    if (USE_MOCK) {
        const records = getRecordsByLedger(ledgerId);
        // 根据月份过滤
        let filtered = records;
        if (month) {
            filtered = records.filter(r => r.date.startsWith(month));
        }
        let totalExpense = 0;
        const breakdownMap = new Map();
        for (const r of filtered) {
            totalExpense += r.amount;
            const cur = breakdownMap.get(r.category_name) || 0;
            breakdownMap.set(r.category_name, cur + r.amount);
        }
        const breakdown = Array.from(breakdownMap.entries()).map(([name, total]) => ({ category_name: name, total }));
        return {
            total_income: 0,
            total_expense: totalExpense,
            balance: -totalExpense,
            breakdown
        };
    }
    const res = await fetch(`${API_BASE}/report?ledger_id=${ledgerId}&month=${month}`);
    return res.json();
}

export async function exportCSV(ledgerId) {
    if (USE_MOCK) {
        alert('演示：CSV导出功能联调时将生成文件。');
        return;
    }
    window.location.href = `${API_BASE}/export?ledger_id=${ledgerId}`;
}