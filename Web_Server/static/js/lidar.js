// Gerenciador de Exibição do LiDAR 2D
let lidarAberto = false;
let lidarCarregando = false;
let lidarTimerStatus = null;

async function updateLidarStatus() {
    const el = document.getElementById('lidar-status');
    if (!el) return;

    try {
        const res = await fetch('/api/lidar_status');
        const s = await res.json();
        el.style.color = s.ativo ? '#2ecc71' : (s.erro ? '#ff4d4d' : '#f1c40f');
        el.innerText = s.mensagem;
    } catch (err) {}
}

function toggleLidar() {
    lidarAberto = !lidarAberto;
    const painel = document.getElementById('lidar-panel');
    const btn = document.getElementById('lidar-btn');
    const feed = document.getElementById('lidar-feed');

    if (painel) painel.style.display = lidarAberto ? 'block' : 'none';
    if (btn) btn.innerText = lidarAberto ? 'OCULTAR LIDAR' : 'VISUALIZAR LIDAR';

    if (lidarAberto) {
        solicitarProximoFrameLidar();
    } else {
        lidarCarregando = false;
        if (feed) feed.removeAttribute('src');
    }
}

function solicitarProximoFrameLidar() {
    if (!lidarAberto || lidarCarregando) return;

    lidarCarregando = true;
    const feed = document.getElementById('lidar-feed');
    const loader = new Image();

    loader.onload = function () {
        if (!lidarAberto) return;
        if (feed) feed.src = loader.src;
        lidarCarregando = false;
        // Sincroniza com a taxa de atualização do monitor
        requestAnimationFrame(() => setTimeout(solicitarProximoFrameLidar, 80)); // ~12 FPS estável
    };

    loader.onerror = function () {
        if (!lidarAberto) return;
        lidarCarregando = false;
        setTimeout(solicitarProximoFrameLidar, 1000);
    };

    loader.src = '/lidar_map.jpg?t=' + Date.now();
}

// Inicia monitoramento de status do processo do LiDAR
lidarTimerStatus = setInterval(updateLidarStatus, 2000);
updateLidarStatus();