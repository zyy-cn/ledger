import * as api from './api.js';

// ---------- 全局变量 ----------
let currentLedgerId = 1;
let currentMonth = getCurrentMonth();

// ---------- 辅助函数 ----------
function getCurrentMonth() {
    const now = new Date();
    return `${now.getFullYear()}-${String(now.getMonth() + 1).padStart(2, '0')}`;
}

// ---------- 核心渲染 ----------
async function loadLedgers() {
    const ledgers = await api.getLedgers();
    const select = document.getElementById('ledgerSelect');
    if (!select) return;
    select.innerHTML = '';
    for (const l of ledgers) {
        const option = document.createElement('option');
        option.value = l.id;
        option.textContent = l.name;
        if (l.id === currentLedgerId) option.selected = true;
        select.appendChild(option);
    }
}

async function loadRecords() {
    const records = await api.getRecords(currentLedgerId);
    const tbody = document.getElementById('recordList');
    if (!tbody) return;
    if (records.length === 0) {
        tbody.innerHTML = '<tr><td colspan="4" class="text-center text-muted">暂无记录</td></tr>';
        return;
    }
    let html = '';
    for (const r of records) {
        html += `
            <tr>
                <td>${r.date}</td>
                <td>${r.category_name}</td>
                <td>¥${r.amount.toFixed(2)}</td>
                <td><button class="btn btn-sm btn-outline-danger delete-btn" data-id="${r.id}">删除</button></td>
            </tr>
        `;
    }
    tbody.innerHTML = html;

    // 绑定删除事件
    document.querySelectorAll('.delete-btn').forEach(btn => {
        btn.addEventListener('click', async (e) => {
            const id = parseInt(btn.getAttribute('data-id'));
            if (confirm('确定删除这条记录吗？')) {
                await api.deleteRecord(id);
                await loadRecords();
                await updateReport();
            }
        });
    });
}

async function updateReport() {
    const report = await api.getReport(currentLedgerId, currentMonth);
    document.getElementById('totalIncome').innerText = `¥${report.total_income.toFixed(2)}`;
    document.getElementById('totalExpense').innerText = `¥${report.total_expense.toFixed(2)}`;
    document.getElementById('balanceAmount').innerText = `¥${report.balance.toFixed(2)}`;

    const pieData = report.breakdown.map(item => ({ name: item.category_name, value: item.total }));
    const chartDom = document.getElementById('pieChart');
    if (chartDom && typeof echarts !== 'undefined') {
        const myChart = echarts.init(chartDom);
        myChart.setOption({
            tooltip: { trigger: 'item' },
            legend: { top: 'bottom' },
            series: [{
                name: '支出占比',
                type: 'pie',
                radius: '50%',
                data: pieData,
                emphasis: { scale: true }
            }]
        });
    }
}

// ---------- 交互事件 ----------
async function addRecordHandler() {
    const amountInput = document.getElementById('amount');
    const categorySelect = document.getElementById('category');
    const dateInput = document.getElementById('date');

    const amount = parseFloat(amountInput.value);
    const categoryId = parseInt(categorySelect.value);
    const date = dateInput.value;

    if (isNaN(amount) || amount <= 0) {
        alert('请输入有效的金额（正数）');
        return;
    }
    if (!date) {
        alert('请选择日期');
        return;
    }

    await api.addRecord(currentLedgerId, categoryId, amount, date);
    await loadRecords();
    await updateReport();
    amountInput.value = '';       // 清空金额
    dateInput.valueAsDate = new Date(); // 重置日期为今天
}

function exportHandler() {
    api.exportCSV(currentLedgerId);
}

async function ledgerChangeHandler(e) {
    currentLedgerId = parseInt(e.target.value);
    await loadRecords();
    await updateReport();
}

async function monthChangeHandler(e) {
    currentMonth = e.target.value;
    await updateReport();
}

function bindNewLedger() {
    const newBtn = document.getElementById('newLedgerBtn');
    const confirmBtn = document.getElementById('confirmNewLedger');
    const modalEl = document.getElementById('newLedgerModal');
    if (!newBtn || !confirmBtn || !modalEl) return;
    const modal = new bootstrap.Modal(modalEl);
    newBtn.onclick = () => modal.show();
    confirmBtn.onclick = async () => {
        const nameInput = document.getElementById('newLedgerName');
        const name = nameInput.value.trim();
        if (!name) {
            alert('请输入账本名称');
            return;
        }
        await api.createLedger(name);
        await loadLedgers();
        modal.hide();
        nameInput.value = '';
    };
}

function bindEvents() {
    const addBtn = document.getElementById('addRecordBtn');
    const exportBtn = document.getElementById('exportBtn');
    const ledgerSelect = document.getElementById('ledgerSelect');
    const monthPicker = document.getElementById('monthPicker');

    if (addBtn) addBtn.onclick = addRecordHandler;
    if (exportBtn) exportBtn.onclick = exportHandler;
    if (ledgerSelect) ledgerSelect.onchange = ledgerChangeHandler;
    if (monthPicker) monthPicker.onchange = monthChangeHandler;
    bindNewLedger();
}

// ---------- 初始化 ----------
async function init() {
    await loadLedgers();
    await loadRecords();
    await updateReport();
    bindEvents();

    // 设置日期选择器默认值
    const dateInput = document.getElementById('date');
    if (dateInput) dateInput.valueAsDate = new Date();
    const monthPicker = document.getElementById('monthPicker');
    if (monthPicker) monthPicker.value = currentMonth;
}

init();