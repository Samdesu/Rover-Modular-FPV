// Gerenciador do Modo de Rede (Wi-Fi Persistente)
let wifiFormCarregado = false;

function atualizarVisualModo() {
    const toggle = document.getElementById('mode-toggle');
    if (!toggle) return;

    const cliente = toggle.checked;
    const clientFields = document.getElementById('client-fields');
    const lblAp = document.getElementById('lbl-ap');
    const lblClient = document.getElementById('lbl-client');

    if (clientFields) clientFields.style.display = cliente ? 'block' : 'none';
    if (lblAp) lblAp.className = cliente ? '' : 'ativo';
    if (lblClient) lblClient.className = cliente ? 'ativo' : '';
}

async function carregarWifi() {
    try {
        const res = await fetch('/api/wifi/config');
        const c = await res.json();

        if (!wifiFormCarregado) {
            const toggle = document.getElementById('mode-toggle');
            const ssidInput = document.getElementById('ssid');
            const passInput = document.getElementById('password');

            if (toggle) toggle.checked = (c.mode === 'client');
            if (ssidInput) ssidInput.value = c.ssid || '';
            if (passInput) passInput.placeholder = c.tem_senha ? '•••••• (salva)' : 'Digite a senha';

            wifiFormCarregado = true;
            atualizarVisualModo();
        }

        const el = document.getElementById('wifi-current');
        if (el) {
            const nomes = { ap: 'HOTSPOT', client: 'CLIENTE', nenhuma: 'SEM CONEXÃO' };
            let txt = 'Salvo: ' + ((c.mode === 'client') ? 'CLIENTE' : 'HOTSPOT') + ' | Ativo: ' + nomes[c.conexao_ativa];
            if (c.ip) txt += ' (' + c.ip + ')';
            el.innerText = txt;
        }
    } catch (err) {}
}

async function applyWifi() {
    const toggle = document.getElementById('mode-toggle');
    const cliente = toggle ? toggle.checked : false;
    const ssidInput = document.getElementById('ssid');
    const passInput = document.getElementById('password');
    const feedback = document.getElementById('wifi-feedback');

    const ssid = ssidInput ? ssidInput.value.trim() : '';
    const password = passInput ? passInput.value : '';

    if (cliente && !ssid) {
        alert("Por favor, digite o SSID da rede.");
        return;
    }

    if (feedback) {
        feedback.style.display = "block";
        feedback.innerText = "Salvando configurações e aplicando perfil...";
    }

    try {
        const res = await fetch('/api/wifi/config', {
            method: 'POST',
            headers: {'Content-Type': 'application/json'},
            body: JSON.stringify({ mode: cliente ? 'client' : 'ap', ssid: ssid, password: password })
        });
        const resData = await res.json();
        if (feedback) feedback.innerText = resData.message;
    } catch (err) {
        if (feedback) feedback.innerText = "Comando em execução. A conexão do Hotspot será alternada.";
    }
}

setInterval(carregarWifi, 4000);
carregarWifi();