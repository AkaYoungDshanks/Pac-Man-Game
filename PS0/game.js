const canvas = document.getElementById('game');
const ctx = canvas.getContext('2d');
const startBtn = document.getElementById('startBtn');
const statusEl = document.getElementById('status');

const W = () => canvas.width;
const H = () => canvas.height;

function clamp(v, lo, hi) {
  return Math.max(lo, Math.min(hi, v));
}

function len2(x, y) {
  return x * x + y * y;
}

function normalize(x, y) {
  const l = Math.hypot(x, y);
  if (l <= 1e-6) return { x: 0, y: 0, l: 0 };
  return { x: x / l, y: y / l, l };
}

function loadImage(src) {
  return new Promise((resolve, reject) => {
    const img = new Image();
    img.onload = () => resolve(img);
    img.onerror = () => reject(new Error(`Failed to load image: ${src}`));
    img.src = src;
  });
}

function loadAudio(src) {
  return new Promise((resolve) => {
    const a = new Audio();
    a.preload = 'auto';

    const onOk = () => resolve(a);
    const onErr = () => resolve(null);

    a.addEventListener('canplaythrough', onOk, { once: true });
    a.addEventListener('loadeddata', onOk, { once: true });
    a.addEventListener('error', onErr, { once: true });

    a.src = src;
  });
}

function tryUnlockAudio(audioEls) {
  return Promise.all(
    audioEls.map(async (a) => {
      try {
        const prevVol = a.volume;
        const prevMuted = a.muted;
        a.muted = true;
        a.volume = 0;
        const p = a.play();
        if (p && typeof p.then === 'function') {
          await p;
        }
        a.pause();
        a.currentTime = 0;
        a.muted = prevMuted;
        a.volume = prevVol;
      } catch {
        // ignore
      }
    })
  );
}

const keys = new Set();
window.addEventListener('keydown', (e) => {
  keys.add(e.key);
  if (['ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', ' '].includes(e.key)) {
    e.preventDefault();
  }
});
window.addEventListener('keyup', (e) => {
  keys.delete(e.key);
});

const GameState = {
  Loading: 'loading',
  Ready: 'ready',
  Playing: 'playing',
  Won: 'won'
};

let state = GameState.Loading;

let assets = {
  sprite: null,
  enemySprite: null,
  win: null,
  collect: null,
  fireworks: null
};

function createCoins() {
  const coins = [];
  const gridCols = 10;
  const gridRows = 6;
  const coinRadius = 10;
  const marginX = 120;
  const marginY = 120;
  const stepX = (W() - 2 * marginX) / (gridCols - 1);
  const stepY = (H() - 2 * marginY) / (gridRows - 1);
  for (let r = 0; r < gridRows; r++) {
    for (let c = 0; c < gridCols; c++) {
      coins.push({
        x: marginX + stepX * c,
        y: marginY + stepY * r,
        r: coinRadius,
        eaten: false
      });
    }
  }
  return coins;
}

let player = null;
let enemy = null;
let coins = null;
let score = 0;

let fireworks = [];
let fireworkSpawnTimer = 0;
let winSoundPlayed = false;

function resetGame() {
  player = {
    x: 600,
    y: 400,
    vx: 0,
    vy: 0,
    accel: 1400,
    maxSpeed: 500,
    dampingPerSecond: 7,
    angle: 0,
    size: 96
  };

  enemy = {
    x: 200,
    y: 200,
    speed: 230,
    size: 96
  };

  coins = createCoins();
  score = 0;
  fireworks = [];
  fireworkSpawnTimer = 0;
  winSoundPlayed = false;
  state = GameState.Playing;
  statusEl.textContent = 'Playing';
}

function playCollect() {
  if (!assets.collect) return;
  try {
    assets.collect.currentTime = 0;
    assets.collect.play();
  } catch {
    // ignore
  }
}

function playFireworks() {
  if (!assets.fireworks) return;
  try {
    assets.fireworks.currentTime = 0;
    assets.fireworks.play();
  } catch {
    // ignore
  }
}

function spawnFirework(x, y) {
  const count = 90 + Math.floor(Math.random() * 70);
  for (let i = 0; i < count; i++) {
    const a = Math.random() * Math.PI * 2;
    const s = 140 + Math.random() * 280;
    fireworks.push({
      x,
      y,
      vx: Math.cos(a) * s,
      vy: Math.sin(a) * s,
      life: 1.4,
      maxLife: 1.4,
      r: 3,
      cr: 80 + Math.floor(Math.random() * 176),
      cg: 80 + Math.floor(Math.random() * 176),
      cb: 80 + Math.floor(Math.random() * 176)
    });
  }
}

function update(dt) {
  if (state === GameState.Playing) {
    let ix = 0;
    let iy = 0;
    if (keys.has('ArrowUp') || keys.has('w') || keys.has('W')) iy -= 1;
    if (keys.has('ArrowDown') || keys.has('s') || keys.has('S')) iy += 1;
    if (keys.has('ArrowLeft') || keys.has('a') || keys.has('A')) ix -= 1;
    if (keys.has('ArrowRight') || keys.has('d') || keys.has('D')) ix += 1;

    const n = normalize(ix, iy);
    if (n.l > 0) {
      player.vx += n.x * player.accel * dt;
      player.vy += n.y * player.accel * dt;
    } else {
      const damping = Math.exp(-player.dampingPerSecond * dt);
      player.vx *= damping;
      player.vy *= damping;
    }

    const sp = Math.hypot(player.vx, player.vy);
    if (sp > player.maxSpeed) {
      const s = player.maxSpeed / sp;
      player.vx *= s;
      player.vy *= s;
    }

    player.x += player.vx * dt;
    player.y += player.vy * dt;

    const halfW = player.size / 2;
    const halfH = player.size / 2;
    if (player.x < -halfW) player.x = W() + halfW;
    if (player.x > W() + halfW) player.x = -halfW;
    if (player.y < -halfH) player.y = H() + halfH;
    if (player.y > H() + halfH) player.y = -halfH;

    if (sp > 1) {
      player.angle = Math.atan2(player.vy, player.vx);
    }

    const toPX = player.x - enemy.x;
    const toPY = player.y - enemy.y;
    const dn = normalize(toPX, toPY);
    if (dn.l > 0) {
      enemy.x += dn.x * enemy.speed * dt;
      enemy.y += dn.y * enemy.speed * dt;
    }

    const eHalfW = enemy.size / 2;
    const eHalfH = enemy.size / 2;
    if (enemy.x < -eHalfW) enemy.x = W() + eHalfW;
    if (enemy.x > W() + eHalfW) enemy.x = -eHalfW;
    if (enemy.y < -eHalfH) enemy.y = H() + eHalfH;
    if (enemy.y > H() + eHalfH) enemy.y = -eHalfH;

    const eatDist = halfW + 10;
    const eatDist2 = eatDist * eatDist;
    for (const c of coins) {
      if (c.eaten) continue;
      if (len2(player.x - c.x, player.y - c.y) <= eatDist2) {
        c.eaten = true;
        score += 1;
        playCollect();
      }
    }

    const hitDist = halfW + eHalfW;
    if (len2(player.x - enemy.x, player.y - enemy.y) <= hitDist * hitDist) {
      resetGame();
      return;
    }

    let allEaten = true;
    for (const c of coins) {
      if (!c.eaten) {
        allEaten = false;
        break;
      }
    }

    if (allEaten) {
      state = GameState.Won;
      statusEl.textContent = 'You Win! Press R to restart';
      fireworks = [];
      fireworkSpawnTimer = 0;
      spawnFirework(W() * 0.5, H() * 0.35);
      if (!winSoundPlayed) {
        winSoundPlayed = true;
        playFireworks();
      }
    }
  }

  if (state === GameState.Won) {
    fireworkSpawnTimer -= dt;
    if (fireworkSpawnTimer <= 0) {
      spawnFirework(W() * (0.1 + Math.random() * 0.8), H() * (0.1 + Math.random() * 0.5));
      fireworkSpawnTimer = 0.55;
    }

    const gx = 0;
    const gy = 380;
    for (let i = fireworks.length - 1; i >= 0; i--) {
      const p = fireworks[i];
      p.life -= dt;
      p.vx += gx * dt;
      p.vy += gy * dt;
      p.x += p.vx * dt;
      p.y += p.vy * dt;
      if (p.life <= 0) {
        fireworks.splice(i, 1);
      }
    }
  }

  if (keys.has('r') || keys.has('R')) {
    resetGame();
  }
}

function drawSprite(img, x, y, size, angleRad, tint) {
  const s = size;
  ctx.save();
  ctx.translate(x, y);
  ctx.rotate(angleRad + Math.PI / 2);
  if (!img) {
    ctx.fillStyle = tint || '#00ff66';
    ctx.fillRect(-s / 2, -s / 2, s, s);
    ctx.restore();
    return;
  }

  ctx.drawImage(img, -s / 2, -s / 2, s, s);
  if (tint) {
    ctx.globalCompositeOperation = 'source-atop';
    ctx.fillStyle = tint;
    ctx.fillRect(-s / 2, -s / 2, s, s);
    ctx.globalCompositeOperation = 'source-over';
  }
  ctx.restore();
}

function render() {
  ctx.clearRect(0, 0, W(), H());

  if (state === GameState.Won) {
    if (assets.win) {
      ctx.drawImage(assets.win, 0, 0, W(), H());
    } else {
      ctx.fillStyle = '#000';
      ctx.fillRect(0, 0, W(), H());
    }

    for (const p of fireworks) {
      const t = p.maxLife > 0 ? p.life / p.maxLife : 0;
      const a = clamp(Math.floor(255 * t), 0, 255);
      ctx.fillStyle = `rgba(${p.cr},${p.cg},${p.cb},${a / 255})`;
      ctx.beginPath();
      ctx.arc(p.x, p.y, p.r, 0, Math.PI * 2);
      ctx.fill();
    }

    ctx.fillStyle = 'rgba(0,0,0,0.35)';
    ctx.fillRect(0, 0, W(), 56);
    ctx.fillStyle = '#e6e9f2';
    ctx.font = '20px system-ui, -apple-system, Segoe UI, Roboto, Arial, sans-serif';
    ctx.fillText('You Win! Press R to restart', 16, 34);
    return;
  }

  ctx.fillStyle = '#050814';
  ctx.fillRect(0, 0, W(), H());

  for (const c of coins) {
    if (c.eaten) continue;
    ctx.fillStyle = '#ffd700';
    ctx.beginPath();
    ctx.arc(c.x, c.y, c.r, 0, Math.PI * 2);
    ctx.fill();
  }

  if (assets.enemySprite) {
    drawSprite(assets.enemySprite, enemy.x, enemy.y, enemy.size, 0, null);
  } else {
    drawSprite(assets.sprite, enemy.x, enemy.y, enemy.size, 0, 'rgba(255,80,80,0.55)');
  }
  drawSprite(assets.sprite, player.x, player.y, player.size, player.angle, null);

  ctx.fillStyle = 'rgba(0,0,0,0.45)';
  ctx.fillRect(0, 0, 220, 56);
  ctx.fillStyle = '#e6e9f2';
  ctx.font = '18px system-ui, -apple-system, Segoe UI, Roboto, Arial, sans-serif';
  ctx.fillText(`Score: ${score}`, 14, 34);
}

let lastT = 0;
function loop(t) {
  const dt = clamp((t - lastT) / 1000, 0, 0.05);
  lastT = t;

  if (state === GameState.Playing || state === GameState.Won) {
    update(dt);
    render();
  }

  requestAnimationFrame(loop);
}

async function init() {
  state = GameState.Loading;
  statusEl.textContent = 'Loading assets...';

  const [spriteImg, enemyImg, winImg] = await Promise.all([
    loadImage('./sprite.png').catch(() => null),
    loadImage('./sprite_2.png').catch(() => null),
    loadImage('./win.jpg').catch(() => null)
  ]);

  const collect = await loadAudio('./collect.wav');

  let fireworksAudio = await loadAudio('./firework.ogg');
  if (!fireworksAudio) {
    fireworksAudio = await loadAudio('./fireworks-12-419031.ogg');
  }

  assets.sprite = spriteImg;
  assets.enemySprite = enemyImg;
  assets.win = winImg;
  assets.collect = collect;
  assets.fireworks = fireworksAudio;

  state = GameState.Ready;
  statusEl.textContent = 'Click Start to enable audio';
}

startBtn.addEventListener('click', async () => {
  if (state === GameState.Loading) return;
  startBtn.disabled = true;
  statusEl.textContent = 'Starting...';

  await tryUnlockAudio([assets.collect, assets.fireworks].filter(Boolean));
  resetGame();
});

init().then(() => {
  requestAnimationFrame(loop);
}).catch((e) => {
  state = GameState.Ready;
  statusEl.textContent = e && e.message ? e.message : 'Failed to init';
});
