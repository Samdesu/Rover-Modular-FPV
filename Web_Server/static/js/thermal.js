const thermalImg = document.getElementById('thermal-feed');

function iniciarFeedTermico() {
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

        // Reconecta apenas se o elemento <img> perdeu a conexão HTTP por falha de rede
        if (thermalImg && (!thermalImg.getAttribute('src') || (thermalImg.complete && thermalImg.naturalWidth === 0))) {
            iniciarFeedTermico();
        }

        if (!s.ativo) {
            el.className = '';
            el.innerText = (s.estado === 'abrindo')
                ? 'Câmera detectada — reconectando...'
                : 'Câmera desconectada ou sem sinal.';
            return;
        }

        let txt;
        if (s.radiometrico) {
            txt = `Alvo: ${s.local.toFixed(1)} °C | Média: ${s.global.toFixed(1)} °C (Min ${s.min.toFixed(1)} / Max ${s.max.toFixed(1)} °C)`;
        } else {
            txt = `Sem escala °C (intensidade rel.) — Local: ${s.local.toFixed(1)} | Global: ${s.global.toFixed(1)}`;
        }
        el.className = s.anomalia ? 'alerta' : '';
        el.innerText = s.anomalia ? ('⚠ HOTSPOT DETECTADO — ' + txt) : ('Normal — ' + txt);
    } catch (err) {}
}

if (thermalImg) {
    thermalImg.onerror = function () {
        setTimeout(iniciarFeedTermico, 1500);
    };
}

iniciarFeedTermico();
setInterval(updateThermalStatus, 1000);
updateThermalStatus();