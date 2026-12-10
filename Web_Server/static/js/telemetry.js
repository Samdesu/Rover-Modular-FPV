// ---------------- Telemetria do Sistema (RPi 5) ----------------
async function updateTelemetry() {
    try {
        const res = await fetch('/api/stats');
        const data = await res.json();
        const t = data.temperatura;
        const tempEl = document.getElementById('cpu-temp');
        if (tempEl) {
            tempEl.innerText = (t === null || t === undefined) ? 'N/D' : t.toFixed(1) + ' °C';
            tempEl.className = 'stat-value' + ((t !== null && t >= 80) ? ' hot' : ((t !== null && t >= 70) ? ' warm' : ''));
        }
        const fanEl = document.getElementById('fan-rpm');
        if (fanEl) fanEl.innerText = (data.rpm === null || data.rpm === undefined) ? 'N/D' : data.rpm + ' RPM';

        const container = document.getElementById('cores-container');
        if (container && Array.isArray(data.cores)) {
            container.innerHTML = '';
            data.cores.forEach((usage, idx) => {
                container.innerHTML += `
                    <div class="core-bar">
                        <div class="label"><span>Núcleo ${idx}</span><span>${usage.toFixed(1)}%</span></div>
                        <div class="bar-bg"><div class="bar-fill" style="width: ${usage}%"></div></div>
                    </div>`;
            });
        }
    } catch (err) {
        console.error('Erro em updateTelemetry:', err);
    }
}
setInterval(updateTelemetry, 1000);
updateTelemetry();

// ---------------- Telemetria e Diagnóstico ESP32 ----------------
function esc(v) {
    if (v === undefined || v === null) return '--';
    return String(v).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
}

function fx(v, d) {
    return (typeof v === 'number') ? v.toFixed(d) : '--';
}

function renderGrid(labels, vals, suffix = '') {
    let html = '';
    for (let i = 0; i < labels.length; i++) {
        const val = (vals && vals.length > i) ? vals[i] : '--';
        html += `<div class="esp-cell"><span>${labels[i]}</span><b>${esc(val)}${suffix}</b></div>`;
    }
    return `<div class="esp-grid">${html}</div>`;
}

function renderGasGrid(sensores, valores) {
    let html = '';
    for (const s of sensores) {
        const val = (valores && valores.length > s.idx) ? valores[s.idx] : undefined;
        const texto = (typeof val === 'number') ? val.toFixed(1) + ' ppm' : '--';
        html += `<div class="esp-cell"><span>${s.nome}</span><b>${texto}</b></div>`;
    }
    return `<div class="esp-grid">${html}</div>`;
}

async function updateEsp32() {
    const st = document.getElementById('esp-status');
    const body = document.getElementById('esp-body');
    if (!st || !body) return;

    try {
        const res = await fetch('/api/esp32');
        const j = await res.json();
        const d = j.dados;

        if (j.online) {
            st.className = 'on';
            st.innerText = '● ESP32 CONECTADA (' + j.porta + ')';
        } else {
            st.className = '';
            st.innerText = d
                ? ('⚠ SEM SINAL há ' + fx(j.idade, 0) + ' s — ' + (j.erro || 'sem pacotes'))
                : (j.erro || 'Aguardando telemetria...');
        }

        if (!d) {
            body.innerHTML = '';
            return;
        }

        body.style.opacity = j.online ? 1 : 0.4;

        const radio = d.radio || {};
        const motors = d.motors || {};
        const gps = d.gps || {};
        const gases = d.gas_ppm || [];
        const ts = (typeof d.ts === 'number') ? (d.ts / 1000).toFixed(2) + ' s' : '--';

        const linkTag = radio.link ? '<span class="tag-active">SIM</span>' : '<span class="tag-inactive">NAO</span>';
        const armTag = radio.arm ? '<span class="tag-active">ARMADO</span>' : '<span class="tag-inactive">DESARMADO</span>';
        const ch5 = (radio.ch5 !== undefined) ? `(Raw: ${radio.ch5})` : '';
        const ch6 = (radio.ch6 !== undefined) ? `(Raw: ${radio.ch6})` : '';

        // 7 sensores de gás (índice 4 = MP-2, omitido)
        const sensoresGas = [
            { nome: 'MQ-3', idx: 2 },
            { nome: 'MQ-4', idx: 0 },
            { nome: 'MQ-5', idx: 5 },
            { nome: 'MQ-6', idx: 1 },
            { nome: 'MQ-7', idx: 7 },
            { nome: 'MQ-8', idx: 6 },
            { nome: 'MQ-9', idx: 3 }
        ];

        body.innerHTML = `
            <div class="esp-sec">
                <div class="esp-sec-title">Rádio ELRS & Estados [${ts}]</div>
                <div class="esp-line">Link: ${linkTag} | Armado(CH5): ${armTag} ${ch5}</div>
                <div class="esp-line">Modo: <b style="color:#00ffcc;">${esc(radio.mode)}</b> ${ch6}</div>
                <div class="esp-line">Sticks: X: <b>${esc(radio.x)}</b> | Y: <b>${esc(radio.y)}</b> | Z: <b>${esc(radio.z)}</b></div>
            </div>
            <div class="esp-sec">
                <div class="esp-sec-title">Motores (Alvo PWM)</div>
                ${renderGrid(['M1(FE)', 'M2(FD)', 'M3(TE)', 'M4(TD)'], motors.tgt)}
            </div>
            <div class="esp-sec">
                <div class="esp-sec-title">Encoders (PCNT)</div>
                ${renderGrid(['Enc 1', 'Enc 2', 'Enc 3', 'Enc 4'], d.enc)}
            </div>
            <div class="esp-sec">
                <div class="esp-sec-title">GPS</div>
                <div class="esp-line">Fix: ${gps.fix ? '<span class="tag-active">SIM</span>' : '<span class="tag-inactive">BUSCANDO</span>'} | Sats: <b>${esc(gps.sats)}</b> | Vel: <b>${fx(gps.spd, 1)} km/h</b></div>
                <div class="esp-line">Pos: Lat <b>${fx(gps.lat, 6)}</b> | Lng <b>${fx(gps.lng, 6)}</b></div>
            </div>
            <div class="esp-sec">
                <div class="esp-sec-title">Gases (PPM)</div>
                ${renderGasGrid(sensoresGas, gases)}
            </div>
        `;
    } catch (err) {
        console.error('Erro em updateEsp32:', err);
    }
}
setInterval(updateEsp32, 250);
updateEsp32();
