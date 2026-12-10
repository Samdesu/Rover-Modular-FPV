// Gerenciador do Feed e Status da Câmera Térmica
const thermalImg = document.getElementById('thermal-feed');
let thermalAtivoAntes = false;

function conectarFeedTermico() {
    if (thermalImg) {
        thermalImg.src = '/thermal_feed?t=' + Date.now();
    }
}

async function updateThermalStatus() {
    const el = document.getElementById('thermal-status');
    if (!el) return;

    try {
        const res = await fetch('/api/thermal_status');
        const s = await res.json();

        if (s.ativo && !thermalAtivoAntes) conectarFeedTermico();
        if (!s.ativo && thermalAtivoAntes && thermalImg) thermalImg.removeAttribute('src');
        thermalAtivoAntes = s.ativo;

        if (!s.ativo) {
            el.className = '';
            el.innerText = (s.estado === 'abrindo') 
                ? 'Câmera detectada — inicializando...' 
                : 'Câmera desconectada.';
            return;
        }

        const txt = `Local: ${s.local.toFixed(1)} | Global: ${s.global.toFixed(1)}`;
        el.className = s.anomalia ? 'alerta' : '';
        el.innerText = s.anomalia ? ('⚠ HOTSPOT DETECTADO — ' + txt) : ('Sem anomalias — ' + txt);
    } catch (err) {}
}

if (thermalImg) {
    thermalImg.onerror = function () {
        if (thermalAtivoAntes) setTimeout(conectarFeedTermico, 2000);
    };
}

// Inicia monitoramento térmico
setInterval(updateThermalStatus, 1000);
updateThermalStatus();