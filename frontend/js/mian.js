// 模拟数据：当前账本下的记录列表
let mockRecords = [
    { id: 1, date: '2026-04-28', category: '餐饮', amount: 48.00 },
    { id: 2, date: '2026-04-27', category: '购物', amount: 199.00 },
    { id: 3, date: '2026-04-26', category: '交通', amount: 12.50 }
];

// 渲染记录列表
function renderRecords() {
    const tbody = document.getElementById('recordList');
    if (!mockRecords.length) {
        tbody.innerHTML = '<tr><td colspan="4" class="text-center text-muted">暂无数据</td></tr>';
        return;
    }
    let html = '';
    mockRecords.forEach(rec => {
        html += `
            <tr>
                <td>${rec.date}</td>
                <td>${rec.category}</td>
                <td>¥${rec.amount.toFixed(2)}</td>
                <td><button class="btn btn-sm btn-outline-danger delete-btn" data-id="${rec.id}">删除</button></td>
            </tr>
        `;
    });
    tbody.innerHTML = html;
    // 绑定删除事件
    document.querySelectorAll('.delete-btn').forEach(btn => {
        btn.addEventListener('click', (e) => {
            const id = parseInt(btn.getAttribute('data-id'));
            if(confirm('确定删除这条记录吗？')) {
                mockRecords = mockRecords.filter(r => r.id !== id);
                renderRecords();
                updateReport(); // 更新报表
            }
        });
    });
}

// 更新月度报表（模拟数据）
function updateReport() {
    // 这里简单计算总支出、总收入（实际应区分收入/支出分类，目前全当支出）
    const totalExpense = mockRecords.reduce((sum, r) => sum + r.amount, 0);
    document.getElementById('totalExpense').innerText = `¥${totalExpense.toFixed(2)}`;
    document.getElementById('totalIncome').innerText = '¥0.00'; // 暂无收入演示
    document.getElementById('balanceAmount').innerText = `¥${(-totalExpense).toFixed(2)}`;
    
    // 饼图：按分类汇总
    const categoryMap = new Map();
    mockRecords.forEach(r => {
        let val = categoryMap.get(r.category) || 0;
        categoryMap.set(r.category, val + r.amount);
    });
    const pieData = Array.from(categoryMap.entries()).map(([name, value]) => ({ name, value }));
    // 渲染ECharts
    const chartDom = document.getElementById('pieChart');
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

// 添加记录（模拟）
document.getElementById('addRecordBtn').addEventListener('click', () => {
    const amount = parseFloat(document.getElementById('amount').value);
    const category = document.getElementById('category').options[document.getElementById('category').selectedIndex].text;
    const date = document.getElementById('date').value;
    if (isNaN(amount) || amount <= 0) {
        alert('请输入有效金额');
        return;
    }
    if (!date) {
        alert('请选择日期');
        return;
    }
    const newId = Date.now();
    mockRecords.unshift({ id: newId, date, category, amount });
    renderRecords();
    updateReport();
    // 清空金额输入框
    document.getElementById('amount').value = '';
});

// 初始化日期默认今天
document.getElementById('date').valueAsDate = new Date();
// 初始渲染
renderRecords();
updateReport();

// 导出CSV（模拟，实际后端返回）
document.getElementById('exportBtn').addEventListener('click', () => {
    alert('CSV导出功能将对接后端API，目前为演示占位');
});

// 新建账本模拟
const newLedgerModal = new bootstrap.Modal(document.getElementById('newLedgerModal'));
document.getElementById('newLedgerBtn').addEventListener('click', () => {
    newLedgerModal.show();
});
document.getElementById('confirmNewLedger').addEventListener('click', () => {
    const name = document.getElementById('newLedgerName').value.trim();
    if(name) alert(`创建账本“${name}”成功（演示）`);
    else alert('请输入账本名称');
    newLedgerModal.hide();
});

// 账本切换模拟
document.getElementById('ledgerSelect').addEventListener('change', (e) => {
    alert(`切换到账本ID: ${e.target.value}（后续对接后端）`);
    // 实际会重新加载记录和报表
});

// 月份切换模拟
document.getElementById('monthPicker').addEventListener('change', (e) => {
    alert(`查看月份: ${e.target.value}（后续对接后端）`);
});