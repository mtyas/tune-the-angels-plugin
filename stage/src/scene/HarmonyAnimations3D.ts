import * as THREE from 'three';
import { ANGELS } from '../choir/angelsConfig';
import type { HarmonyDef } from '../types';
import { getRadialGlowTexture } from './ProceduralTextures';

interface SparkParticle {
  vx: number;
  vy: number;
  vz: number;
  life: number;
  maxLife: number;
  mode: 'spiral' | 'snowfall' | 'burst' | 'rise' | 'orbit';
  angle: number;
  radius: number;
}

const AURORA_VERT = /* glsl */ `
  varying vec2 vUv;
  uniform float uTime;
  void main() {
    vUv = uv;
    vec3 pos = position;
    float wave = sin(uv.x * 16.0 + uTime * 0.7) * 0.42 + cos(uv.x * 9.0 - uTime * 0.45) * 0.32;
    pos.z += wave;
    pos.y += sin(uv.x * 12.0 + uTime * 0.55) * 0.25;
    gl_Position = projectionMatrix * modelViewMatrix * vec4(pos, 1.0);
  }
`;

const AURORA_FRAG = /* glsl */ `
  varying vec2 vUv;
  uniform float uTime;
  uniform float uOpacity;
  uniform vec3 uColorA;
  uniform vec3 uColorB;

  void main() {
    float curtain = sin(vUv.x * 28.0 + uTime * 0.8) * 0.35
                  + sin(vUv.x * 52.0 - uTime * 1.15) * 0.25 + 0.55;
    float vertFade = smoothstep(0.0, 0.22, vUv.y) * smoothstep(1.0, 0.28, vUv.y);
    float edgeFade = smoothstep(0.0, 0.14, vUv.x) * smoothstep(1.0, 0.86, vUv.x);
    vec3 col = mix(uColorA, uColorB, clamp(vUv.y * 1.25 + curtain * 0.2, 0.0, 1.0));
    float alpha = clamp(curtain * vertFade * edgeFade * uOpacity, 0.0, 0.92);
    gl_FragColor = vec4(col, alpha);
  }
`;

export class HarmonyAnimations3D {
  readonly group = new THREE.Group();

  private burstPoints: THREE.Points;
  private burstPositions: Float32Array;
  private burstMaterial: THREE.PointsMaterial;
  private particles: SparkParticle[] = [];

  private pulseRings: THREE.Mesh[] = [];
  private auroraRibbon: THREE.Mesh;
  private auroraMat: THREE.ShaderMaterial;
  private starBeam: THREE.Mesh;
  private starBeamMat: THREE.MeshBasicMaterial;
  private tritoneArcs: THREE.Line[] = [];

  private activeHarmony: HarmonyDef | null = null;
  private nearHarmony: HarmonyDef | null = null;
  private proximity = 0;
  private smoothProx = 0;
  private effectTimer = 0;
  private effectDuration = 4.5;

  private readonly tmpColorA = new THREE.Color();
  private readonly tmpColorB = new THREE.Color();
  private readonly defaultColorA = new THREE.Color(0x2dd4bf);
  private readonly defaultColorB = new THREE.Color(0x818cf8);

  constructor(particleCount: number) {
    // Soft spherical radial particle burst system
    this.burstPositions = new Float32Array(particleCount * 3);
    for (let i = 0; i < particleCount; i++) {
      this.burstPositions[i * 3 + 1] = -50;
      this.particles.push({
        vx: 0,
        vy: 0,
        vz: 0,
        life: 99,
        maxLife: 1,
        mode: 'spiral',
        angle: 0,
        radius: 1,
      });
    }
    const geo = new THREE.BufferGeometry();
    geo.setAttribute('position', new THREE.BufferAttribute(this.burstPositions, 3));
    this.burstMaterial = new THREE.PointsMaterial({
      map: getRadialGlowTexture(),
      color: 0xffd166,
      size: 0.34,
      transparent: true,
      opacity: 0,
      blending: THREE.AdditiveBlending,
      depthWrite: false,
    });
    this.burstPoints = new THREE.Points(geo, this.burstMaterial);
    this.group.add(this.burstPoints);

    // Expanding horizontal harmony resonance rings
    for (let i = 0; i < 3; i++) {
      const ring = new THREE.Mesh(
        new THREE.RingGeometry(0.82, 0.94, 64),
        new THREE.MeshBasicMaterial({
          color: 0xffd166,
          side: THREE.DoubleSide,
          transparent: true,
          opacity: 0,
          blending: THREE.AdditiveBlending,
          depthWrite: false,
        }),
      );
      ring.rotation.x = -Math.PI / 2;
      ring.position.y = 0.06 + i * 0.4;
      ring.userData.delay = i * 0.45;
      this.pulseRings.push(ring);
      this.group.add(ring);
    }

    // Photorealistic shader-animated Aurora Borealis curtain
    const arcGeo = new THREE.CylinderGeometry(8.5, 9.6, 3.4, 72, 8, true, -Math.PI * 0.46, Math.PI * 0.92);
    this.auroraMat = new THREE.ShaderMaterial({
      vertexShader: AURORA_VERT,
      fragmentShader: AURORA_FRAG,
      uniforms: {
        uTime: { value: 0 },
        uOpacity: { value: 0.14 },
        uColorA: { value: new THREE.Color(0x2dd4bf) },
        uColorB: { value: new THREE.Color(0x818cf8) },
      },
      side: THREE.DoubleSide,
      transparent: true,
      blending: THREE.AdditiveBlending,
      depthWrite: false,
    });
    this.auroraRibbon = new THREE.Mesh(arcGeo, this.auroraMat);
    this.auroraRibbon.position.set(0, 6.2, -3.2);
    this.auroraRibbon.rotation.y = Math.PI;
    this.group.add(this.auroraRibbon);

    // Star of Bethlehem vertical celestial beam
    this.starBeamMat = new THREE.MeshBasicMaterial({
      color: 0xffe484,
      transparent: true,
      opacity: 0,
      side: THREE.DoubleSide,
      blending: THREE.AdditiveBlending,
      depthWrite: false,
    });
    this.starBeam = new THREE.Mesh(new THREE.ConeGeometry(3.5, 10.2, 32, 1, true), this.starBeamMat);
    this.starBeam.position.set(0, 5.1, -0.2);
    this.group.add(this.starBeam);

    // Energy arcs linking the 4 angels
    for (let i = 0; i < 3; i++) {
      const a0 = ANGELS[i];
      const a1 = ANGELS[i + 1];
      const pts: THREE.Vector3[] = [];
      for (let s = 0; s <= 14; s++) {
        const u = s / 14;
        pts.push(
          new THREE.Vector3(
            a0.stageX + (a1.stageX - a0.stageX) * u,
            1.8 + Math.sin(u * Math.PI) * 0.7,
            a0.stageZ + (a1.stageZ - a0.stageZ) * u,
          ),
        );
      }
      const lineGeo = new THREE.BufferGeometry().setFromPoints(pts);
      const line = new THREE.Line(
        lineGeo,
        new THREE.LineBasicMaterial({
          color: 0xffd166,
          transparent: true,
          opacity: 0,
          blending: THREE.AdditiveBlending,
        }),
      );
      this.tritoneArcs.push(line);
      this.group.add(line);
    }
  }

  setProximity(proximity: number, nearHarmony: HarmonyDef | null): void {
    this.proximity = Math.max(0, Math.min(1, proximity));
    this.nearHarmony = nearHarmony;
  }

  trigger(harmony: HarmonyDef): void {
    this.activeHarmony = harmony;
    this.effectTimer = this.effectDuration;

    const primary = new THREE.Color(harmony.color);
    const secondary = new THREE.Color(harmony.secondaryColor);

    this.burstMaterial.color.copy(primary);
    this.auroraMat.uniforms.uColorA.value.copy(primary);
    this.auroraMat.uniforms.uColorB.value.copy(secondary);
    this.starBeamMat.color.copy(primary);

    for (const r of this.pulseRings) {
      (r.material as THREE.MeshBasicMaterial).color.copy(primary);
    }
    for (const line of this.tritoneArcs) {
      (line.material as THREE.LineBasicMaterial).color.copy(primary);
    }

    const mode: SparkParticle['mode'] =
      harmony.id === 'minor' || harmony.id === 'diminished'
        ? 'snowfall'
        : harmony.id === 'tritone' || harmony.id === 'dominant7'
          ? 'burst'
          : harmony.id === 'augmented' || harmony.id === 'major7'
            ? 'orbit'
            : harmony.id === 'halfDim7' || harmony.id === 'organum5'
              ? 'rise'
              : 'spiral';

    const count = this.particles.length;
    for (let i = 0; i < count; i++) {
      const p = this.particles[i];
      p.life = 0;
      p.maxLife = 2.6 + Math.random() * 1.8;
      p.mode = mode;
      p.angle = (i / count) * Math.PI * 2 + Math.random() * 0.4;
      p.radius = 0.6 + Math.random() * 3.8;

      if (mode === 'snowfall') {
        this.burstPositions[i * 3] = (Math.random() - 0.5) * 9.0;
        this.burstPositions[i * 3 + 1] = 3.5 + Math.random() * 4.5;
        this.burstPositions[i * 3 + 2] = (Math.random() - 0.5) * 4.0;
        p.vx = (Math.random() - 0.5) * 0.6;
        p.vy = -1.2 - Math.random() * 1.1;
        p.vz = (Math.random() - 0.5) * 0.6;
      } else if (mode === 'burst') {
        const angel = ANGELS[i % 4];
        this.burstPositions[i * 3] = angel.stageX;
        this.burstPositions[i * 3 + 1] = 1.6;
        this.burstPositions[i * 3 + 2] = angel.stageZ;
        const speed = 1.4 + Math.random() * 2.5;
        const theta = Math.random() * Math.PI * 2;
        const phi = (Math.random() - 0.2) * Math.PI * 0.6;
        p.vx = Math.cos(theta) * Math.cos(phi) * speed;
        p.vy = Math.abs(Math.sin(phi)) * speed + 0.8;
        p.vz = Math.sin(theta) * Math.cos(phi) * speed;
      } else {
        const angel = ANGELS[i % 4];
        this.burstPositions[i * 3] = angel.stageX + Math.cos(p.angle) * 0.45;
        this.burstPositions[i * 3 + 1] = 0.3 + Math.random() * 0.9;
        this.burstPositions[i * 3 + 2] = angel.stageZ + Math.sin(p.angle) * 0.45;
        p.vx = Math.cos(p.angle) * 0.5;
        p.vy = 0.9 + Math.random() * 1.5;
        p.vz = Math.sin(p.angle) * 0.5;
      }
    }
    (this.burstPoints.geometry.attributes.position as THREE.BufferAttribute).needsUpdate = true;
  }

  update(dt: number, time: number): { activeColor: string | null; intensity: number } {
    this.smoothProx += (this.proximity - this.smoothProx) * Math.min(1, dt * 4.5);
    this.auroraMat.uniforms.uTime.value = time;

    // Celebratory burst envelope + continuous pre-harmony proximity shimmer
    let celebEnvelope = 0;
    if (this.effectTimer > 0 && this.activeHarmony) {
      this.effectTimer = Math.max(0, this.effectTimer - dt);
      const norm = this.effectTimer / this.effectDuration;
      celebEnvelope = Math.sin(Math.min(1, (1 - norm) * 4) * Math.PI * 0.5) * Math.pow(norm, 0.65);
    }

    const proxFloor = this.smoothProx * this.smoothProx * 0.72;
    const combinedIntensity = Math.max(celebEnvelope, proxFloor);
    const activeDef = celebEnvelope > 0.02 && this.activeHarmony ? this.activeHarmony : this.nearHarmony;
    const activeColorHex = activeDef?.color ?? '#7dd3fc';

    if (activeDef && celebEnvelope <= 0.02) {
      const colA = this.tmpColorA.set(activeDef.color);
      const colB = this.tmpColorB.set(activeDef.secondaryColor);
      this.auroraMat.uniforms.uColorA.value.lerp(colA, dt * 3);
      this.auroraMat.uniforms.uColorB.value.lerp(colB, dt * 3);
      this.starBeamMat.color.lerp(colA, dt * 3);
      for (const r of this.pulseRings) {
        (r.material as THREE.MeshBasicMaterial).color.lerp(colA, dt * 3);
      }
      for (const l of this.tritoneArcs) {
        (l.material as THREE.LineBasicMaterial).color.lerp(colA, dt * 3);
      }
    } else if (!activeDef) {
      this.auroraMat.uniforms.uColorA.value.lerp(this.defaultColorA, dt * 1.5);
      this.auroraMat.uniforms.uColorB.value.lerp(this.defaultColorB, dt * 1.5);
    }

    // Aurora gently glows in the night sky and swells dramatically as harmony approaches!
    this.auroraMat.uniforms.uOpacity.value = 0.14 + proxFloor * 0.55 + celebEnvelope * 0.65;
    this.auroraRibbon.rotation.z = Math.sin(time * 0.55) * 0.05;

    // Star beam builds with harmony proximity & peaks on lock
    const hasStarBeam =
      activeDef && (activeDef.id === 'major' || activeDef.id === 'major7' || activeDef.id === 'organum5' || activeDef.id === 'major6');
    const starBeamOpacity = proxFloor * 0.18 + (hasStarBeam ? celebEnvelope * 0.28 : celebEnvelope * 0.10);
    this.starBeamMat.opacity = starBeamOpacity;
    this.starBeam.visible = starBeamOpacity > 0.004;

    // Expanding horizontal resonance rings respond continuously when proximity > 0.22 OR celebrating
    for (let i = 0; i < this.pulseRings.length; i++) {
      const ring = this.pulseRings[i];
      const mat = ring.material as THREE.MeshBasicMaterial;
      let opacity = 0;
      if (celebEnvelope > 0.02) {
        const elapsed = this.effectDuration - this.effectTimer;
        const t = Math.max(0, elapsed - (ring.userData.delay as number));
        const cycle = (t * 0.55) % 1;
        ring.scale.setScalar(1.0 + cycle * 6.5);
        ring.position.y =
          this.activeHarmony?.id === 'sus4' || this.activeHarmony?.id === 'organum5'
            ? 0.2 + cycle * 4.5
            : 0.08 + i * 0.35;
        opacity = celebEnvelope * (1 - cycle) * 0.55;
      } else if (this.smoothProx > 0.18) {
        const cycle = ((time * 0.42 + i * 0.33) % 1);
        ring.scale.setScalar(1.2 + cycle * (3.2 * this.smoothProx));
        ring.position.y = 0.08 + i * 0.15;
        opacity = this.smoothProx * (1 - cycle) * 0.32;
      }
      mat.opacity = opacity;
      ring.visible = opacity > 0.004;
    }

    // Arcs linking voices glow warmly as voices converge!
    const isTense = activeDef && (activeDef.id === 'tritone' || activeDef.id === 'diminished' || activeDef.id === 'dominant7');
    const arcOpacity =
      celebEnvelope > 0.02
        ? celebEnvelope * (isTense ? 0.85 : 0.42)
        : Math.max(0, this.smoothProx - 0.15) * 0.55;
    const arcVisible = arcOpacity > 0.004;

    for (let i = 0; i < this.tritoneArcs.length; i++) {
      const line = this.tritoneArcs[i];
      (line.material as THREE.LineBasicMaterial).opacity = arcOpacity;
      line.visible = arcVisible;
      if (arcOpacity > 0.01) {
        const posAttr = line.geometry.attributes.position as THREE.BufferAttribute;
        const a0 = ANGELS[i];
        const a1 = ANGELS[i + 1];
        for (let s = 0; s <= 14; s++) {
          const u = s / 14;
          const jitter = isTense ? Math.sin(time * 24 + s * 2 + i) * 0.12 : Math.sin(time * 4 + s) * 0.04;
          posAttr.setXYZ(
            s,
            a0.stageX + (a1.stageX - a0.stageX) * u,
            1.75 + Math.sin(u * Math.PI) * 0.65 + jitter,
            a0.stageZ + (a1.stageZ - a0.stageZ) * u,
          );
        }
        posAttr.needsUpdate = true;
      }
    }

    // Celebratory particle burst
    const burstOpacity = Math.min(0.95, celebEnvelope * 1.15);
    this.burstMaterial.opacity = burstOpacity;
    this.burstPoints.visible = burstOpacity > 0.004 && celebEnvelope > 0.01;
    if (celebEnvelope > 0.01) {
      for (let i = 0; i < this.particles.length; i++) {
        const p = this.particles[i];
        if (p.life < p.maxLife) {
          p.life += dt;
          if (p.mode === 'spiral' || p.mode === 'orbit') {
            p.angle += dt * (p.mode === 'orbit' ? 1.8 : 3.0);
            this.burstPositions[i * 3] += Math.cos(p.angle) * dt * 0.85;
            this.burstPositions[i * 3 + 1] += p.vy * dt;
            this.burstPositions[i * 3 + 2] += Math.sin(p.angle) * dt * 0.85;
          } else {
            this.burstPositions[i * 3] += p.vx * dt;
            this.burstPositions[i * 3 + 1] += p.vy * dt;
            this.burstPositions[i * 3 + 2] += p.vz * dt;
            if (p.mode === 'burst') p.vy -= dt * 1.4;
          }
        } else {
          this.burstPositions[i * 3 + 1] = -50;
        }
      }
      (this.burstPoints.geometry.attributes.position as THREE.BufferAttribute).needsUpdate = true;
    }

    return { activeColor: activeDef ? activeColorHex : null, intensity: combinedIntensity };
  }
}
