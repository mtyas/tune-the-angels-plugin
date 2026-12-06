import * as THREE from 'three';

let cachedSnowTex: THREE.CanvasTexture | null = null;
let cachedStoneBump: THREE.CanvasTexture | null = null;
let cachedBrocadeBump: THREE.CanvasTexture | null = null;
let cachedRoseTex: THREE.CanvasTexture | null = null;
let cachedMarbleTex: THREE.CanvasTexture | null = null;

export function getRadialGlowTexture(): THREE.CanvasTexture {
  if (cachedSnowTex) return cachedSnowTex;
  const canvas = document.createElement('canvas');
  canvas.width = 128;
  canvas.height = 128;
  const ctx = canvas.getContext('2d')!;
  const grad = ctx.createRadialGradient(64, 64, 2, 64, 64, 62);
  grad.addColorStop(0.0, 'rgba(255,255,255,1.0)');
  grad.addColorStop(0.28, 'rgba(240,248,255,0.85)');
  grad.addColorStop(0.62, 'rgba(180,220,255,0.28)');
  grad.addColorStop(1.0, 'rgba(180,220,255,0.0)');
  ctx.fillStyle = grad;
  ctx.fillRect(0, 0, 128, 128);
  const tex = new THREE.CanvasTexture(canvas);
  tex.colorSpace = THREE.SRGBColorSpace;
  cachedSnowTex = tex;
  return tex;
}

export function getStoneBumpTexture(): THREE.CanvasTexture {
  if (cachedStoneBump) return cachedStoneBump;
  const canvas = document.createElement('canvas');
  canvas.width = 256;
  canvas.height = 256;
  const ctx = canvas.getContext('2d')!;
  ctx.fillStyle = '#8a8a8a';
  ctx.fillRect(0, 0, 256, 256);

  // Subtle grain noise
  for (let i = 0; i < 3600; i++) {
    const x = (Math.sin(i * 12.9898) * 43758.5453) % 1;
    const y = (Math.sin(i * 78.233) * 19341.123) % 1;
    const px = Math.abs(x) * 256;
    const py = Math.abs(y) * 256;
    const lum = 105 + Math.floor(Math.abs(Math.sin(i * 3.17)) * 75);
    ctx.fillStyle = `rgb(${lum},${lum},${lum})`;
    ctx.fillRect(px, py, 2, 2);
  }

  // Ashlar stone joints
  ctx.strokeStyle = '#3c3c3c';
  ctx.lineWidth = 3;
  for (let row = 0; row < 4; row++) {
    const y = row * 64;
    ctx.beginPath();
    ctx.moveTo(0, y);
    ctx.lineTo(256, y);
    ctx.stroke();
    const off = (row % 2) * 64;
    for (let col = 0; col < 3; col++) {
      const x = (col * 128 + off) % 256;
      ctx.beginPath();
      ctx.moveTo(x, y);
      ctx.lineTo(x, y + 64);
      ctx.stroke();
    }
  }

  const tex = new THREE.CanvasTexture(canvas);
  tex.wrapS = THREE.RepeatWrapping;
  tex.wrapT = THREE.RepeatWrapping;
  tex.repeat.set(3, 3);
  cachedStoneBump = tex;
  return tex;
}

export function getSilkBrocadeBumpTexture(): THREE.CanvasTexture {
  if (cachedBrocadeBump) return cachedBrocadeBump;
  const canvas = document.createElement('canvas');
  canvas.width = 256;
  canvas.height = 256;
  const ctx = canvas.getContext('2d')!;
  ctx.fillStyle = '#808080';
  ctx.fillRect(0, 0, 256, 256);

  // Fine woven damask diamond & fleur-de-lis motif
  ctx.strokeStyle = '#9e9e9e';
  ctx.lineWidth = 1.5;
  for (let y = -32; y <= 288; y += 32) {
    for (let x = -32; x <= 288; x += 32) {
      ctx.beginPath();
      ctx.moveTo(x, y - 14);
      ctx.quadraticCurveTo(x + 10, y, x, y + 14);
      ctx.quadraticCurveTo(x - 10, y, x, y - 14);
      ctx.stroke();

      ctx.fillStyle = '#bababa';
      ctx.beginPath();
      ctx.arc(x + 16, y + 16, 2.5, 0, Math.PI * 2);
      ctx.fill();
    }
  }

  const tex = new THREE.CanvasTexture(canvas);
  tex.wrapS = THREE.RepeatWrapping;
  tex.wrapT = THREE.RepeatWrapping;
  tex.repeat.set(4, 5);
  cachedBrocadeBump = tex;
  return tex;
}

export function getMarbleFloorTexture(): THREE.CanvasTexture {
  if (cachedMarbleTex) return cachedMarbleTex;
  const canvas = document.createElement('canvas');
  canvas.width = 512;
  canvas.height = 512;
  const ctx = canvas.getContext('2d')!;
  ctx.fillStyle = '#0e192e';
  ctx.fillRect(0, 0, 512, 512);

  // Subtle swirling marble veins
  for (let i = 0; i < 18; i++) {
    ctx.strokeStyle = i % 3 === 0 ? 'rgba(130, 175, 240, 0.16)' : 'rgba(246, 211, 101, 0.08)';
    ctx.lineWidth = 1 + (i % 3);
    ctx.beginPath();
    let x = (i * 53) % 512;
    let y = 0;
    ctx.moveTo(x, y);
    for (let s = 1; s <= 12; s++) {
      x += Math.sin(i * 2.1 + s * 0.8) * 34;
      y = (s / 12) * 512;
      ctx.lineTo(x, y);
    }
    ctx.stroke();
  }

  // Cathedral brass & stone tile inlay grid
  ctx.strokeStyle = 'rgba(245, 200, 100, 0.22)';
  ctx.lineWidth = 2;
  for (let i = 0; i <= 512; i += 128) {
    ctx.beginPath();
    ctx.moveTo(i, 0);
    ctx.lineTo(i, 512);
    ctx.stroke();
    ctx.beginPath();
    ctx.moveTo(0, i);
    ctx.lineTo(512, i);
    ctx.stroke();
  }

  const tex = new THREE.CanvasTexture(canvas);
  tex.wrapS = THREE.RepeatWrapping;
  tex.wrapT = THREE.RepeatWrapping;
  tex.repeat.set(6, 6);
  tex.colorSpace = THREE.SRGBColorSpace;
  cachedMarbleTex = tex;
  return tex;
}

export function getRoseWindowTexture(): THREE.CanvasTexture {
  if (cachedRoseTex) return cachedRoseTex;
  const canvas = document.createElement('canvas');
  canvas.width = 512;
  canvas.height = 512;
  const ctx = canvas.getContext('2d')!;
  const cx = 256;
  const cy = 256;

  ctx.fillStyle = '#040812';
  ctx.fillRect(0, 0, 512, 512);

  // Outer stained-glass rings
  const palette = ['#2563eb', '#9333ea', '#e11d48', '#f59e0b', '#0d9488', '#38bdf8'];
  const petals = 12;

  for (let ring = 3; ring >= 1; ring--) {
    const outerR = ring === 3 ? 236 : ring === 2 ? 168 : 96;
    const innerR = ring === 3 ? 174 : ring === 2 ? 102 : 34;
    for (let p = 0; p < petals; p++) {
      const a0 = (p / petals) * Math.PI * 2;
      const a1 = ((p + 1) / petals) * Math.PI * 2;
      const grad = ctx.createRadialGradient(cx, cy, innerR, cx, cy, outerR);
      const col = palette[(p + ring * 2) % palette.length];
      grad.addColorStop(0, '#fef08a');
      grad.addColorStop(0.35, col);
      grad.addColorStop(1, '#1e1b4b');

      ctx.beginPath();
      ctx.arc(cx, cy, outerR, a0 + 0.025, a1 - 0.025);
      ctx.arc(cx, cy, innerR, a1 - 0.025, a0 + 0.025, true);
      ctx.closePath();
      ctx.fillStyle = grad;
      ctx.fill();

      ctx.strokeStyle = '#090d16';
      ctx.lineWidth = 6;
      ctx.stroke();
    }
  }

  // Luminous golden Star of Bethlehem core
  const coreGrad = ctx.createRadialGradient(cx, cy, 4, cx, cy, 42);
  coreGrad.addColorStop(0, '#ffffff');
  coreGrad.addColorStop(0.55, '#fde047');
  coreGrad.addColorStop(1, '#d97706');
  ctx.fillStyle = coreGrad;
  ctx.beginPath();
  ctx.arc(cx, cy, 38, 0, Math.PI * 2);
  ctx.fill();
  ctx.strokeStyle = '#111827';
  ctx.lineWidth = 6;
  ctx.stroke();

  const tex = new THREE.CanvasTexture(canvas);
  tex.colorSpace = THREE.SRGBColorSpace;
  cachedRoseTex = tex;
  return tex;
}

/**
 * Bake a lightweight, photorealistic environment reflection cubemap using PMREMGenerator
 * so metallic halos, satin robes, and marble sanctuary floors receive realistic highlights.
 */
export function buildSanctuaryEnvMap(renderer: THREE.WebGLRenderer): THREE.Texture {
  const pmrem = new THREE.PMREMGenerator(renderer);
  pmrem.compileEquirectangularShader();

  const envScene = new THREE.Scene();
  envScene.background = new THREE.Color(0x0b1730);

  // Upper moonlit sky & aurora bounce
  const topPanel = new THREE.Mesh(
    new THREE.PlaneGeometry(24, 24),
    new THREE.MeshBasicMaterial({ color: 0x3b82f6, side: THREE.DoubleSide }),
  );
  topPanel.position.set(0, 10, 0);
  topPanel.rotation.x = Math.PI / 2;
  envScene.add(topPanel);

  // Warm rose-window & altar candelabra softboxes
  const warmAlt = new THREE.Mesh(
    new THREE.PlaneGeometry(14, 10),
    new THREE.MeshBasicMaterial({ color: 0xffcf70, side: THREE.DoubleSide }),
  );
  warmAlt.position.set(0, 3.5, -10);
  envScene.add(warmAlt);

  const sideCool = new THREE.Mesh(
    new THREE.PlaneGeometry(10, 10),
    new THREE.MeshBasicMaterial({ color: 0x67e8f9, side: THREE.DoubleSide }),
  );
  sideCool.position.set(10, 4, 2);
  sideCool.rotation.y = -Math.PI / 2;
  envScene.add(sideCool);

  const sideWarm = new THREE.Mesh(
    new THREE.PlaneGeometry(10, 10),
    new THREE.MeshBasicMaterial({ color: 0xfdba74, side: THREE.DoubleSide }),
  );
  sideWarm.position.set(-10, 3, 2);
  sideWarm.rotation.y = Math.PI / 2;
  envScene.add(sideWarm);

  const rt = pmrem.fromScene(envScene, 0.04);
  for (const mesh of [topPanel, warmAlt, sideCool, sideWarm]) {
    mesh.geometry.dispose();
    (mesh.material as THREE.Material).dispose();
  }
  pmrem.dispose();
  return rt.texture;
}
