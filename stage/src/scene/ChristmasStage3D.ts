import * as THREE from 'three';
import { OrbitControls } from 'three/examples/jsm/controls/OrbitControls.js';
import { EffectComposer } from 'three/examples/jsm/postprocessing/EffectComposer.js';
import { OutputPass } from 'three/examples/jsm/postprocessing/OutputPass.js';
import { RenderPass } from 'three/examples/jsm/postprocessing/RenderPass.js';
import { UnrealBloomPass } from 'three/examples/jsm/postprocessing/UnrealBloomPass.js';
import { ANGELS } from '../choir/angelsConfig';
import type { AngelComputedState, AngelTelemetry, HarmonyDef, QualityMode } from '../types';
import { AngelMesh3D } from './AngelMesh3D';
import { HarmonyAnimations3D } from './HarmonyAnimations3D';
import {
  buildSanctuaryEnvMap,
  getRadialGlowTexture,
  getRoseWindowTexture,
  getStoneBumpTexture,
} from './ProceduralTextures';

export class ChristmasStage3D {
  private container: HTMLElement;
  private renderer: THREE.WebGLRenderer;
  private composer: EffectComposer | null = null;
  private bloomPass: UnrealBloomPass | null = null;
  private scene: THREE.Scene;
  private camera: THREE.PerspectiveCamera;
  private controls: OrbitControls;

  private angels: AngelMesh3D[] = [];
  private harmonyAnim: HarmonyAnimations3D;

  private snowPoints: THREE.Points;
  private snowPositions: Float32Array;
  private snowSpeeds: Float32Array;
  private snowActiveCount: number;

  private starOfBethlehem: THREE.Group;
  private starCoreMat: THREE.MeshBasicMaterial;
  private roseWindowMat: THREE.MeshStandardMaterial | null = null;
  private cloudGroup: THREE.Group = new THREE.Group();
  private cloudMat: THREE.MeshStandardMaterial | null = null;
  private cathedralArches: THREE.Mesh[] = [];
  private reverbFloorRings: THREE.Mesh[] = [];
  private candleFlames: { mesh: THREE.Mesh; light?: THREE.PointLight; phase: number; baseY: number }[] = [];
  private harmonyLight: THREE.PointLight;
  private moonLight: THREE.DirectionalLight;

  private raycaster = new THREE.Raycaster();
  private pointer = new THREE.Vector2();
  private pointerDownPos = { x: 0, y: 0 };
  private hitMeshes: THREE.Mesh[] = [];
  private readonly tmpArchColor = new THREE.Color();
  private readonly defaultArchColor = new THREE.Color(0x7dd3fc);
  private readonly teleByIndex: Array<AngelTelemetry | undefined> = [undefined, undefined, undefined, undefined];

  private targetCameraPos = new THREE.Vector3(0, 2.3, 8.2);
  private targetLookAt = new THREE.Vector3(0, 1.1, 0);
  private userOrbited = false;
  private animatingReset = true;

  private selectedAngel = 0;
  private reverbLevel = 0;
  private harmonyProximity = 0;
  private viewAllMode = true;
  private isMobileLayout = false;
  private qualityMode: QualityMode = 'auto';
  private useBloom = true;

  onAngelClick: ((index: number) => void) | null = null;
  onCameraOrbitChange: ((orbited: boolean) => void) | null = null;

  constructor(container: HTMLElement) {
    this.container = container;
    const isSmallDevice = /Android|iPhone|iPad|iPod|Mobile/i.test(navigator.userAgent) || window.innerWidth < 820;

    this.renderer = new THREE.WebGLRenderer({
      antialias: !isSmallDevice,
      powerPreference: 'high-performance',
      alpha: false,
    });
    this.renderer.toneMapping = THREE.ACESFilmicToneMapping;
    this.renderer.toneMappingExposure = 1.12;
    this.renderer.shadowMap.enabled = !isSmallDevice;
    this.renderer.shadowMap.type = THREE.PCFSoftShadowMap;
    this.container.appendChild(this.renderer.domElement);

    this.scene = new THREE.Scene();
    this.scene.background = new THREE.Color(0x050a18);
    this.scene.fog = new THREE.FogExp2(0x060d20, 0.036);
    this.scene.environment = buildSanctuaryEnvMap(this.renderer);

    this.camera = new THREE.PerspectiveCamera(46, 1, 0.1, 110);

    // Interactive OrbitControls (drag to orbit, scroll/pinch to zoom, two-finger/right-drag to pan)
    this.controls = new OrbitControls(this.camera, this.renderer.domElement);
    this.controls.enableDamping = true;
    this.controls.dampingFactor = 0.065;
    this.controls.minDistance = 3.2;
    this.controls.maxDistance = 21.0;
    this.controls.minPolarAngle = 0.18;
    this.controls.maxPolarAngle = Math.PI * 0.485;
    this.controls.panSpeed = 0.65;
    this.controls.rotateSpeed = 0.75;
    this.controls.zoomSpeed = 0.85;
    this.controls.addEventListener('start', () => {
      if (!this.userOrbited) {
        this.userOrbited = true;
        this.animatingReset = false;
        this.onCameraOrbitChange?.(true);
      } else {
        this.animatingReset = false;
      }
    });

    // Atmospheric Sanctuary Lighting
    const hemi = new THREE.HemisphereLight(0x9ec5ff, 0x1b2038, 0.78);
    this.scene.add(hemi);

    this.moonLight = new THREE.DirectionalLight(0xdbeafe, 1.4);
    this.moonLight.position.set(4.5, 10, 6.5);
    if (!isSmallDevice) {
      this.moonLight.castShadow = true;
      this.moonLight.shadow.mapSize.set(1024, 1024);
      this.moonLight.shadow.camera.near = 1;
      this.moonLight.shadow.camera.far = 28;
      this.moonLight.shadow.camera.left = -7;
      this.moonLight.shadow.camera.right = 7;
      this.moonLight.shadow.camera.top = 7;
      this.moonLight.shadow.camera.bottom = -3;
    }
    this.scene.add(this.moonLight);

    const rimLight = new THREE.DirectionalLight(0xffd79b, 0.75);
    rimLight.position.set(-4, 5, -7);
    this.scene.add(rimLight);

    this.harmonyLight = new THREE.PointLight(0xffd166, 0.0, 20);
    this.harmonyLight.position.set(0, 4.2, 1.5);
    this.scene.add(this.harmonyLight);

    // Post-processing Composer + Subtle Cathedral Bloom
    this.setupComposer();

    // Build Sanctuary Environment, Cathedral Stonework, Rose Window & Foliage
    this.buildStageEnvironment(isSmallDevice);
    this.starOfBethlehem = this.buildStarOfBethlehem();
    this.starCoreMat = (this.starOfBethlehem.children[0] as THREE.Mesh).material as THREE.MeshBasicMaterial;
    this.scene.add(this.starOfBethlehem);
    this.buildCathedralReverbStructure();

    // 4 Sculptural Expressive Angels (start sleeping & bowed)
    for (const cfg of ANGELS) {
      const angelMesh = new AngelMesh3D(cfg, !isSmallDevice);
      this.angels.push(angelMesh);
      this.hitMeshes.push(angelMesh.hitMesh);
      this.scene.add(angelMesh.group);
    }

    // Harmony Particle, Shader Aurora & Light Choreography
    this.harmonyAnim = new HarmonyAnimations3D(isSmallDevice ? 150 : 300);
    this.scene.add(this.harmonyAnim.group);

    // Soft Glowing Radial Snowflakes
    const maxSnow = 620;
    this.snowActiveCount = isSmallDevice ? 220 : 540;
    this.snowPositions = new Float32Array(maxSnow * 3);
    this.snowSpeeds = new Float32Array(maxSnow);
    for (let i = 0; i < maxSnow; i++) {
      this.snowPositions[i * 3] = (Math.random() - 0.5) * 22;
      this.snowPositions[i * 3 + 1] = Math.random() * 12;
      this.snowPositions[i * 3 + 2] = (Math.random() - 0.5) * 18 - 1;
      this.snowSpeeds[i] = 0.55 + Math.random() * 0.9;
    }
    const snowGeo = new THREE.BufferGeometry();
    snowGeo.setAttribute('position', new THREE.BufferAttribute(this.snowPositions, 3));
    snowGeo.setDrawRange(0, this.snowActiveCount);
    this.snowPoints = new THREE.Points(
      snowGeo,
      new THREE.PointsMaterial({
        map: getRadialGlowTexture(),
        color: 0xeef6ff,
        size: 0.16,
        transparent: true,
        opacity: 0.78,
        blending: THREE.AdditiveBlending,
        depthWrite: false,
      }),
    );
    this.scene.add(this.snowPoints);

    // Pointer tap detection (distinguishes quick click/tap from OrbitControls drag!)
    this.renderer.domElement.addEventListener('pointerdown', this.handlePointerDown);
    this.renderer.domElement.addEventListener('pointerup', this.handlePointerUp);
    window.addEventListener('resize', this.resize);
    this.resize();
    // Place camera cleanly on initial frame
    this.camera.position.copy(this.targetCameraPos);
    this.controls.target.copy(this.targetLookAt);
    this.controls.update();
  }

  private setupComposer(): void {
    const w = Math.max(1, this.container.clientWidth || 800);
    const h = Math.max(1, this.container.clientHeight || 600);
    this.composer = new EffectComposer(this.renderer);
    this.composer.addPass(new RenderPass(this.scene, this.camera));
    this.bloomPass = new UnrealBloomPass(new THREE.Vector2(w, h), 0.22, 0.45, 0.86);
    this.composer.addPass(this.bloomPass);
    this.composer.addPass(new OutputPass());
  }

  private buildStageEnvironment(isSmallDevice: boolean): void {
    const stoneBump = getStoneBumpTexture();

    // Snowy exterior ground beneath the drifting choir cloud
    const ground = new THREE.Mesh(
      new THREE.CircleGeometry(32, 56),
      new THREE.MeshStandardMaterial({
        color: 0xcfe0fa,
        roughness: 0.92,
        metalness: 0.02,
      }),
    );
    ground.rotation.x = -Math.PI / 2;
    ground.position.y = -0.38;
    ground.receiveShadow = true;
    this.scene.add(ground);

    // Big White Fluffy Cloud cradle around & beneath the 4 angels (no front barrier!)
    this.buildFluffyCloudStage(isSmallDevice);

    // Limestone Gothic Sanctuary Material
    const stoneMat = new THREE.MeshStandardMaterial({
      color: 0x3b4963,
      bumpMap: stoneBump,
      bumpScale: 0.045,
      roughness: 0.78,
      metalness: 0.08,
    });

    // Twin Gothic Stone Choir Columns & Pointed Vault Rib Arch behind Angels
    for (const side of [-1, 1]) {
      const colGroup = new THREE.Group();
      colGroup.position.set(side * 3.9, 0, -3.9);

      const plinth = new THREE.Mesh(new THREE.BoxGeometry(0.85, 0.45, 0.85), stoneMat);
      plinth.position.y = 0.225;
      colGroup.add(plinth);

      const shaft = new THREE.Mesh(new THREE.CylinderGeometry(0.28, 0.34, 5.2, 16), stoneMat);
      shaft.position.y = 2.85;
      shaft.castShadow = !isSmallDevice;
      colGroup.add(shaft);

      const cap = new THREE.Mesh(new THREE.CylinderGeometry(0.46, 0.28, 0.35, 16), stoneMat);
      cap.position.y = 5.45;
      colGroup.add(cap);

      this.scene.add(colGroup);
    }

    // Glowing Stained-Glass Rose Window centered high in the Gothic backdrop
    this.roseWindowMat = new THREE.MeshStandardMaterial({
      map: getRoseWindowTexture(),
      emissiveMap: getRoseWindowTexture(),
      emissive: new THREE.Color(0xffffff),
      emissiveIntensity: 0.75,
      roughness: 0.2,
      metalness: 0.1,
    });
    const roseFrame = new THREE.Mesh(new THREE.TorusGeometry(1.75, 0.14, 14, 48), stoneMat);
    roseFrame.position.set(0, 4.1, -5.2);
    this.scene.add(roseFrame);

    const roseGlass = new THREE.Mesh(new THREE.CircleGeometry(1.72, 48), this.roseWindowMat);
    roseGlass.position.set(0, 4.1, -5.22);
    this.scene.add(roseGlass);

    // Distant Moonlit Alpine Peaks Silhouette
    const mountainMat = new THREE.MeshStandardMaterial({
      color: 0x162442,
      roughness: 0.92,
      metalness: 0.05,
    });
    const peaks = [
      [-14, -18, 4.8, 7.5],
      [-7, -20, 5.5, 9.2],
      [8, -19, 5.2, 8.8],
      [15, -17, 4.6, 7.2],
    ];
    for (const [mx, mz, mr, mh] of peaks) {
      const peak = new THREE.Mesh(new THREE.ConeGeometry(mr, mh, 7), mountainMat);
      peak.position.set(mx, mh * 0.45 - 0.5, mz);
      this.scene.add(peak);
    }

    // Starry Sky Dome points (soft radial glow!)
    const starCount = isSmallDevice ? 190 : 420;
    const starPos = new Float32Array(starCount * 3);
    for (let i = 0; i < starCount; i++) {
      const r = 24 + Math.random() * 14;
      const theta = Math.random() * Math.PI * 2;
      const phi = Math.random() * Math.PI * 0.42;
      starPos[i * 3] = r * Math.cos(theta) * Math.cos(phi);
      starPos[i * 3 + 1] = 3.0 + r * Math.sin(phi);
      starPos[i * 3 + 2] = r * Math.sin(theta) * Math.cos(phi) - 6;
    }
    const starGeo = new THREE.BufferGeometry();
    starGeo.setAttribute('position', new THREE.BufferAttribute(starPos, 3));
    this.scene.add(
      new THREE.Points(
        starGeo,
        new THREE.PointsMaterial({
          map: getRadialGlowTexture(),
          color: 0xfff5d6,
          size: 0.24,
          transparent: true,
          opacity: 0.85,
          blending: THREE.AdditiveBlending,
          depthWrite: false,
        }),
      ),
    );

    // Snow-laden Pine Trees framing the sanctuary
    const pineMat = new THREE.MeshStandardMaterial({ color: 0x0f3227, roughness: 0.85 });
    const snowCapMat = new THREE.MeshStandardMaterial({ color: 0xeaf3ff, roughness: 0.78 });
    const trunkMat = new THREE.MeshStandardMaterial({ color: 0x3b271c, roughness: 0.9 });

    const trunkGeo = new THREE.CylinderGeometry(0.14, 0.22, 0.9, 8);
    const tierConeGeos: THREE.ConeGeometry[] = [];
    const tierCapGeos: THREE.ConeGeometry[] = [];
    for (let tier = 0; tier < 3; tier++) {
      const radius = 1.05 - tier * 0.24;
      const height = 1.4 - tier * 0.15;
      tierConeGeos.push(new THREE.ConeGeometry(radius, height, 10));
      tierCapGeos.push(new THREE.ConeGeometry(radius * 0.62, height * 0.42, 10));
    }

    const treePositions = [
      [-6.8, -3.5, 1.25],
      [-5.6, -5.9, 1.55],
      [5.6, -5.9, 1.52],
      [6.8, -3.5, 1.28],
      [-8.0, -0.4, 1.15],
      [8.0, -0.4, 1.18],
    ];
    for (const [tx, tz, sc] of treePositions) {
      const tree = new THREE.Group();
      tree.position.set(tx, 0, tz);
      tree.scale.setScalar(sc);

      const trunk = new THREE.Mesh(trunkGeo, trunkMat);
      trunk.position.y = 0.45;
      tree.add(trunk);

      for (let tier = 0; tier < 3; tier++) {
        const height = 1.4 - tier * 0.15;
        const y = 1.25 + tier * 0.82;
        const cone = new THREE.Mesh(tierConeGeos[tier], pineMat);
        cone.position.y = y;
        tree.add(cone);

        const cap = new THREE.Mesh(tierCapGeos[tier], snowCapMat);
        cap.position.y = y + height * 0.3;
        tree.add(cap);
      }
      this.scene.add(tree);
    }

    // Ornate Brass Sanctuary Candelabras with Flickering Warm Candles
    const brassMat = new THREE.MeshPhysicalMaterial({ color: 0xf6c453, metalness: 0.9, roughness: 0.24 });
    const waxMat = new THREE.MeshStandardMaterial({ color: 0xfff8e7, roughness: 0.5 });
    const flameMat = new THREE.MeshBasicMaterial({ color: 0xffd166 });
    const standGeo = new THREE.CylinderGeometry(0.04, 0.18, 1.85, 12);
    const crossbarGeo = new THREE.CylinderGeometry(0.025, 0.025, 0.62, 8);
    const candleGeo = new THREE.CylinderGeometry(0.032, 0.035, 0.26, 10);
    const flameGeo = new THREE.ConeGeometry(0.026, 0.085, 8);

    for (const [cx, cz] of [
      [-4.75, 0.2],
      [4.75, 0.2],
    ]) {
      const cand = new THREE.Group();
      cand.position.set(cx, 0, cz);

      const stand = new THREE.Mesh(standGeo, brassMat);
      stand.position.y = 0.925;
      cand.add(stand);

      const crossbar = new THREE.Mesh(crossbarGeo, brassMat);
      crossbar.rotation.z = Math.PI / 2;
      crossbar.position.y = 1.85;
      cand.add(crossbar);

      for (const offset of [-0.26, 0, 0.26]) {
        const candle = new THREE.Mesh(candleGeo, waxMat);
        candle.position.set(offset, 1.98, 0);
        cand.add(candle);

        const flame = new THREE.Mesh(flameGeo, flameMat);
        flame.position.set(offset, 2.15, 0);
        cand.add(flame);
        this.candleFlames.push({
          mesh: flame,
          phase: Math.random() * 10,
          baseY: 2.15,
        });
      }

      const pl = new THREE.PointLight(0xffb454, 2.2, 9);
      pl.position.set(cx, 2.25, cz);
      this.scene.add(pl);
      this.candleFlames[this.candleFlames.length - 1].light = pl;

      this.scene.add(cand);
    }
  }

  private buildFluffyCloudStage(isSmallDevice: boolean): void {
    this.cloudGroup = new THREE.Group();
    this.cloudMat = new THREE.MeshStandardMaterial({
      color: 0xffffff,
      emissive: new THREE.Color(0xe0eeff),
      emissiveIntensity: 0.3,
      roughness: 0.9,
      metalness: 0.0,
    });

    const segW = isSmallDevice ? 14 : 20;
    const segH = isSmallDevice ? 11 : 16;
    const unitSphere = new THREE.SphereGeometry(1, segW, segH);

    // [x, y, z, rx, ry, rz] — low broad pillows beneath & forward (no barrier!), billowing sides & rear bank
    const puffs: Array<[number, number, number, number, number, number]> = [
      // Core bed beneath the 4 angels (top surface around y = -0.02..+0.08)
      [-3.15, -0.44, -0.35, 1.75, 0.50, 1.35],
      [-1.05, -0.45, -0.82, 1.75, 0.51, 1.40],
      [1.05, -0.45, -0.82, 1.75, 0.51, 1.40],
      [3.15, -0.44, -0.35, 1.75, 0.50, 1.35],
      [0, -0.48, -0.25, 2.35, 0.52, 1.55],
      [-2.1, -0.42, 0.35, 1.55, 0.46, 1.22],
      [0, -0.44, 0.55, 1.75, 0.45, 1.25],
      [2.1, -0.42, 0.35, 1.55, 0.46, 1.22],

      // Soft front billowing fringe (kept low below y = +0.06 so angels remain completely unobstructed)
      [-3.95, -0.38, 0.62, 1.25, 0.42, 1.05],
      [-2.85, -0.40, 1.15, 1.32, 0.40, 1.02],
      [-1.45, -0.42, 1.38, 1.45, 0.38, 1.08],
      [0, -0.44, 1.50, 1.52, 0.37, 1.05],
      [1.45, -0.42, 1.38, 1.45, 0.38, 1.08],
      [2.85, -0.40, 1.15, 1.32, 0.40, 1.02],
      [3.95, -0.38, 0.62, 1.25, 0.42, 1.05],

      // Mid fluff clusters nestled gently between & around robes
      [-4.15, -0.24, -0.25, 1.15, 0.48, 1.05],
      [-2.15, -0.32, -0.68, 1.05, 0.40, 0.92],
      [0, -0.34, -0.92, 1.12, 0.40, 0.95],
      [2.15, -0.32, -0.68, 1.05, 0.40, 0.92],
      [4.15, -0.24, -0.25, 1.15, 0.48, 1.05],

      // Left & Right billowing cloud wings
      [-4.85, -0.02, -0.45, 1.35, 0.72, 1.25],
      [-4.55, 0.22, -1.25, 1.28, 0.76, 1.20],
      [-5.35, -0.18, 0.35, 1.15, 0.56, 1.08],
      [4.85, -0.02, -0.45, 1.35, 0.72, 1.25],
      [4.55, 0.22, -1.25, 1.28, 0.76, 1.20],
      [5.35, -0.18, 0.35, 1.15, 0.56, 1.08],

      // Celestial back cloud bank framing behind the angels
      [-3.65, 0.08, -1.85, 1.48, 0.72, 1.22],
      [-2.20, 0.16, -2.25, 1.55, 0.78, 1.28],
      [-0.75, 0.22, -2.42, 1.62, 0.80, 1.32],
      [0.75, 0.22, -2.42, 1.62, 0.80, 1.32],
      [2.20, 0.16, -2.25, 1.55, 0.78, 1.28],
      [3.65, 0.08, -1.85, 1.48, 0.72, 1.22],

      // Extra upper-rear cumulus curls
      [-2.95, 0.44, -2.75, 1.15, 0.65, 1.05],
      [-1.15, 0.52, -2.95, 1.25, 0.68, 1.05],
      [1.15, 0.52, -2.95, 1.25, 0.68, 1.05],
      [2.95, 0.44, -2.75, 1.15, 0.65, 1.05],
    ];

    const cloudInstanced = new THREE.InstancedMesh(unitSphere, this.cloudMat, puffs.length);
    cloudInstanced.receiveShadow = !isSmallDevice;
    const dummy = new THREE.Object3D();
    for (let i = 0; i < puffs.length; i++) {
      const [x, y, z, rx, ry, rz] = puffs[i];
      dummy.position.set(x, y, z);
      dummy.scale.set(rx, ry, rz);
      dummy.updateMatrix();
      cloudInstanced.setMatrixAt(i, dummy.matrix);
    }
    cloudInstanced.instanceMatrix.needsUpdate = true;
    this.cloudGroup.add(cloudInstanced);

    // Feathery volumetric mist sprites softening the cloud contours & angels' hem
    const glowTex = getRadialGlowTexture();
    const mistCoords: Array<[number, number, number, number]> = [
      [-4.6, 0.25, -0.6, 2.8],
      [-3.2, 0.08, 0.6, 2.4],
      [-1.6, 0.05, 1.05, 2.5],
      [0, 0.04, 1.2, 2.7],
      [1.6, 0.05, 1.05, 2.5],
      [3.2, 0.08, 0.6, 2.4],
      [4.6, 0.25, -0.6, 2.8],
      [-3.4, 0.45, -1.8, 3.0],
      [-1.2, 0.55, -2.1, 3.1],
      [1.2, 0.55, -2.1, 3.1],
      [3.4, 0.45, -1.8, 3.0],
      [0, 0.75, -2.6, 3.3],
    ];
    const spMat = new THREE.SpriteMaterial({
      map: glowTex,
      color: 0xf4f9ff,
      transparent: true,
      opacity: 0.26,
      depthWrite: false,
    });
    for (const [mx, my, mz, sc] of mistCoords) {
      const sp = new THREE.Sprite(spMat);
      sp.position.set(mx, my, mz);
      sp.scale.set(sc, sc * 0.62, 1);
      this.cloudGroup.add(sp);
    }

    this.scene.add(this.cloudGroup);
  }

  private buildStarOfBethlehem(): THREE.Group {
    const g = new THREE.Group();
    g.position.set(0, 6.2, -3.5);

    const core = new THREE.Mesh(
      new THREE.OctahedronGeometry(0.32, 0),
      new THREE.MeshBasicMaterial({ color: 0xfff6c8 }),
    );
    g.add(core);

    const rayMat = new THREE.MeshBasicMaterial({
      color: 0xffe082,
      transparent: true,
      opacity: 0.85,
      blending: THREE.AdditiveBlending,
    });
    const vRay = new THREE.Mesh(new THREE.OctahedronGeometry(0.12, 0), rayMat);
    vRay.scale.set(0.6, 8.5, 0.6);
    const hRay = new THREE.Mesh(new THREE.OctahedronGeometry(0.12, 0), rayMat);
    hRay.scale.set(6.5, 0.6, 0.6);
    g.add(vRay, hRay);

    return g;
  }

  private buildCathedralReverbStructure(): void {
    // 6 luminous Gothic arches that bloom smoothly as Reverb & Harmony Proximity rise
    for (let i = 0; i < 6; i++) {
      const arch = new THREE.Mesh(
        new THREE.TorusGeometry(4.6 + i * 0.85, 0.036, 10, 52, Math.PI),
        new THREE.MeshBasicMaterial({
          color: 0x7dd3fc,
          transparent: true,
          opacity: 0.0,
          blending: THREE.AdditiveBlending,
          depthWrite: false,
        }),
      );
      arch.position.set(0, 0.05, -0.4 - i * 1.12);
      arch.visible = false;
      this.cathedralArches.push(arch);
      this.scene.add(arch);
    }

    // Concentric expanding acoustic rings on the sanctuary perimeter
    for (let i = 0; i < 4; i++) {
      const ring = new THREE.Mesh(
        new THREE.RingGeometry(5.6 + i * 1.35, 5.72 + i * 1.35, 72),
        new THREE.MeshBasicMaterial({
          color: 0xfde68a,
          side: THREE.DoubleSide,
          transparent: true,
          opacity: 0.0,
          blending: THREE.AdditiveBlending,
          depthWrite: false,
        }),
      );
      ring.rotation.x = -Math.PI / 2;
      ring.position.y = 0.03;
      ring.visible = false;
      this.reverbFloorRings.push(ring);
      this.scene.add(ring);
    }
  }

  private handlePointerDown = (e: PointerEvent): void => {
    this.pointerDownPos = { x: e.clientX, y: e.clientY };
  };

  private handlePointerUp = (e: PointerEvent): void => {
    // Only treat as angel tap/click if user did not drag to orbit
    const dist = Math.hypot(e.clientX - this.pointerDownPos.x, e.clientY - this.pointerDownPos.y);
    if (dist > 6) return;

    const rect = this.renderer.domElement.getBoundingClientRect();
    this.pointer.x = ((e.clientX - rect.left) / rect.width) * 2 - 1;
    this.pointer.y = -((e.clientY - rect.top) / rect.height) * 2 + 1;

    this.raycaster.setFromCamera(this.pointer, this.camera);
    const hits = this.raycaster.intersectObjects(this.hitMeshes, false);
    if (hits.length > 0) {
      const idx = hits[0].object.userData.angelIndex;
      if (typeof idx === 'number') {
        this.onAngelClick?.(idx);
      }
    }
  };

  setSelectedAngel(index: number): void {
    this.selectedAngel = index;
    this.angels.forEach((a, i) => a.setSelected(i === index));
    if (!this.viewAllMode) {
      this.updateCameraTarget();
      this.animatingReset = true;
    }
  }

  setViewAllMode(all: boolean): void {
    this.viewAllMode = all;
    this.userOrbited = false;
    this.animatingReset = true;
    this.onCameraOrbitChange?.(false);
    this.updateCameraTarget();
  }

  resetCameraView(): void {
    this.userOrbited = false;
    this.animatingReset = true;
    this.onCameraOrbitChange?.(false);
    this.updateCameraTarget();
  }

  setAngelAwake(index: number, awake: boolean): void {
    this.angels[index]?.setAwake(awake);
  }

  setAngelMuted(index: number, muted: boolean): void {
    this.angels[index]?.setMuted(muted);
  }

  setShowTract(show: boolean): void {
    for (const a of this.angels) a.setShowTract(show);
  }

  setReverbLevel(level: number): void {
    this.reverbLevel = level;
  }

  setHarmonyProximity(proximity: number, nearHarmony: HarmonyDef | null): void {
    this.harmonyProximity = Math.max(0, Math.min(1, proximity));
    this.harmonyAnim.setProximity(this.harmonyProximity, nearHarmony);
    for (const a of this.angels) a.setHarmonyProximity(this.harmonyProximity);
  }

  setQualityMode(mode: QualityMode): void {
    this.qualityMode = mode;
    this.applyQualityAndPixelRatio();
  }

  triggerHarmonyCelebration(harmony: HarmonyDef): void {
    this.harmonyAnim.trigger(harmony);
    for (const a of this.angels) a.triggerCelebration(1.0);
  }

  private updateCameraTarget(): void {
    const aspect = this.camera.aspect || 1;
    this.isMobileLayout = aspect < 0.85 || window.innerWidth < 768;

    if (this.viewAllMode) {
      const targetFov = aspect < 0.65 ? 54 : aspect < 1.0 ? 50 : 45;
      if (Math.abs(this.camera.fov - targetFov) > 0.5) {
        this.camera.fov = targetFov;
        this.camera.updateProjectionMatrix();
      }
      const tanHalfV = Math.tan(THREE.MathUtils.degToRad(targetFov * 0.5));
      const tanHalfH = tanHalfV * aspect;
      const zForWidth = 3.85 / Math.max(0.18, tanHalfH);

      if (aspect < 0.72) {
        const z = Math.max(10.8, Math.min(16.8, zForWidth));
        this.targetCameraPos.set(0, 2.75, z);
        this.targetLookAt.set(0, -0.35, 0);
      } else if (aspect < 1.15) {
        const z = Math.max(8.6, Math.min(12.2, zForWidth));
        this.targetCameraPos.set(0, 2.35, z);
        this.targetLookAt.set(0, 0.75, 0);
      } else {
        const z = Math.max(7.6, Math.min(9.6, zForWidth));
        this.targetCameraPos.set(0, 2.15, z);
        this.targetLookAt.set(0, 1.05, 0);
      }
    } else {
      if (Math.abs(this.camera.fov - 46) > 0.5) {
        this.camera.fov = 46;
        this.camera.updateProjectionMatrix();
      }
      const angel = ANGELS[this.selectedAngel] ?? ANGELS[0];
      const zOff = this.isMobileLayout ? 5.2 : 4.2;
      const yLook = this.isMobileLayout ? 0.85 : 1.35;
      this.targetCameraPos.set(angel.stageX * 0.85, 1.85, angel.stageZ + zOff);
      this.targetLookAt.set(angel.stageX, yLook, angel.stageZ);
    }
  }

  private applyQualityAndPixelRatio(): void {
    const isSmall = /Android|iPhone|iPad|iPod|Mobile/i.test(navigator.userAgent) || window.innerWidth < 820;
    let maxDpr = 2.0;
    let snowCount = 540;
    let useBloom = true;

    if (this.qualityMode === 'eco') {
      maxDpr = 1.15;
      snowCount = 200;
      useBloom = false;
    } else if (this.qualityMode === 'auto' && isSmall) {
      maxDpr = 1.25;
      snowCount = 240;
      useBloom = true;
    }

    const dpr = Math.min(window.devicePixelRatio || 1, maxDpr);
    this.renderer.setPixelRatio(dpr);
    this.composer?.setPixelRatio(dpr);
    this.useBloom = useBloom;
    this.snowActiveCount = snowCount;
    this.snowPoints.geometry.setDrawRange(0, snowCount);
  }

  resize = (): void => {
    const w = Math.max(1, this.container.clientWidth);
    const h = Math.max(1, this.container.clientHeight);
    this.camera.aspect = w / h;
    this.camera.updateProjectionMatrix();
    this.applyQualityAndPixelRatio();
    this.renderer.setSize(w, h, false);
    this.composer?.setSize(w, h);
    this.bloomPass?.resolution.set(w, h);
    if (!this.userOrbited) {
      this.updateCameraTarget();
      this.animatingReset = true;
    }
  };

  render(
    dt: number,
    time: number,
    states: AngelComputedState[],
    teles: AngelTelemetry[],
    deviationsCents: number[],
  ): void {
    // OrbitControls handles damping every frame; only lerp toward default framing when resetting or auto-framing
    if (this.animatingReset && !this.userOrbited) {
      const camLerp = Math.min(1, dt * 5.0);
      this.camera.position.lerp(this.targetCameraPos, camLerp);
      this.controls.target.lerp(this.targetLookAt, camLerp);
      if (
        this.camera.position.distanceTo(this.targetCameraPos) < 0.025 &&
        this.controls.target.distanceTo(this.targetLookAt) < 0.025
      ) {
        this.animatingReset = false;
      }
    }
    this.controls.update();

    // Update Angels
    this.teleByIndex[0] = undefined;
    this.teleByIndex[1] = undefined;
    this.teleByIndex[2] = undefined;
    this.teleByIndex[3] = undefined;
    for (let i = 0; i < teles.length; i++) {
      const t = teles[i];
      if (t && t.index >= 0 && t.index < 4) this.teleByIndex[t.index] = t;
    }
    for (let i = 0; i < 4; i++) {
      this.angels[i].update(dt, time, states[i], this.teleByIndex[i], deviationsCents[i] ?? 0);
    }

    // Update Falling Radial Snow
    for (let i = 0; i < this.snowActiveCount; i++) {
      let y = this.snowPositions[i * 3 + 1] - this.snowSpeeds[i] * dt;
      const x = this.snowPositions[i * 3] + Math.sin(time * 0.8 + i) * 0.24 * dt;
      if (y < 0) y = 11.5;
      this.snowPositions[i * 3] = x;
      this.snowPositions[i * 3 + 1] = y;
    }
    (this.snowPoints.geometry.attributes.position as THREE.BufferAttribute).needsUpdate = true;

    // Flicker Sanctuary Candelabra Flames
    for (let i = 0; i < this.candleFlames.length; i++) {
      const f = this.candleFlames[i];
      const flick = 1 + Math.sin(time * 11 + f.phase) * 0.14 + Math.cos(time * 17 + f.phase * 1.7) * 0.10;
      f.mesh.scale.set(1, flick, 1);
      f.mesh.position.y = f.baseY + (flick - 1) * 0.02;
      if (f.light) {
        f.light.intensity = 2.0 + flick * 0.35;
      }
    }

    // Star of Bethlehem gentle pulse
    this.starOfBethlehem.rotation.z = Math.sin(time * 0.45) * 0.08;
    const starScale = 1 + Math.sin(time * 2.2) * 0.08 + Math.min(0.65, this.reverbLevel * 0.05 + this.harmonyProximity * 0.25);
    this.starOfBethlehem.scale.setScalar(starScale);

    // Harmony animations, proximity bloom & dynamic lighting
    const fx = this.harmonyAnim.update(dt, time);
    if (fx.activeColor && fx.intensity > 0.01) {
      this.harmonyLight.color.set(fx.activeColor);
      this.harmonyLight.intensity = fx.intensity * 2.2;
      this.starCoreMat.color.set(fx.activeColor);
    } else {
      this.harmonyLight.intensity *= Math.max(0, 1 - dt * 4);
      this.starCoreMat.color.setHex(0xfff6c8);
    }

    // Rose stained glass blooms warmly with reverb & harmony proximity
    if (this.roseWindowMat) {
      this.roseWindowMat.emissiveIntensity = 0.55 + this.harmonyProximity * 0.42 + fx.intensity * 0.45;
    }

    // Gentle breathing drift & glow on the choir's white fluffy cloud
    this.cloudGroup.position.y = Math.sin(time * 0.65) * 0.025;
    if (this.cloudMat) {
      this.cloudMat.emissiveIntensity = 0.28 + this.harmonyProximity * 0.14 + fx.intensity * 0.16;
    }

    // Bloom post-processing responds dynamically without washing out angel details
    if (this.bloomPass) {
      this.bloomPass.strength = 0.18 + this.harmonyProximity * 0.14 + fx.intensity * 0.16;
    }

    // Cathedral Reverb Architecture swells with BOTH reverbLevel AND real-time harmonyProximity!
    const revNorm = Math.min(1, this.reverbLevel / 8 + this.harmonyProximity * 0.42);
    const hasActiveColor = Boolean(fx.activeColor && fx.intensity > 0.05);
    if (hasActiveColor && fx.activeColor) {
      this.tmpArchColor.set(fx.activeColor);
    }
    const archScale = 0.88 + revNorm * 0.42;
    for (let idx = 0; idx < this.cathedralArches.length; idx++) {
      const arch = this.cathedralArches[idx];
      const threshold = idx / 6;
      const visibleStrength = Math.max(0, Math.min(1, (revNorm - threshold * 0.68) * 2.2));
      const isVisible = visibleStrength > 0.005;
      arch.visible = isVisible;
      if (!isVisible) continue;
      const mat = arch.material as THREE.MeshBasicMaterial;
      mat.opacity = visibleStrength * (0.12 + Math.sin(time * 1.4 - idx * 0.6) * 0.04 + fx.intensity * 0.24);
      arch.scale.setScalar(archScale);
      if (hasActiveColor) {
        mat.color.lerp(this.tmpArchColor, dt * 3);
      } else {
        mat.color.lerp(this.defaultArchColor, dt * 0.8);
      }
    }

    for (let idx = 0; idx < this.reverbFloorRings.length; idx++) {
      const ring = this.reverbFloorRings[idx];
      const threshold = idx / 4;
      const visibleStrength = Math.max(0, Math.min(1, (revNorm - threshold * 0.55) * 2.0));
      const isVisible = visibleStrength > 0.005;
      ring.visible = isVisible;
      if (!isVisible) continue;
      const mat = ring.material as THREE.MeshBasicMaterial;
      mat.opacity = visibleStrength * (0.14 + fx.intensity * 0.24);
      ring.scale.setScalar(1 + revNorm * 0.32 + Math.sin(time * 1.2 - idx) * 0.02);
    }

    if (this.useBloom && this.composer) {
      this.composer.render(dt);
    } else {
      this.renderer.render(this.scene, this.camera);
    }
  }

  dispose(): void {
    this.renderer.domElement.removeEventListener('pointerdown', this.handlePointerDown);
    this.renderer.domElement.removeEventListener('pointerup', this.handlePointerUp);
    window.removeEventListener('resize', this.resize);
    this.controls.dispose();
    this.composer?.dispose();
    this.renderer.dispose();
  }
}
