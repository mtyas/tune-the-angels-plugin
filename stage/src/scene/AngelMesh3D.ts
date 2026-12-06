import * as THREE from 'three';
import type { AngelComputedState, AngelConfig, AngelTelemetry } from '../types';
import { getRadialGlowTexture, getSilkBrocadeBumpTexture } from './ProceduralTextures';

interface SharedAngelGeometries {
  selGeo: THREE.RingGeometry;
  skirtGeo: THREE.LatheGeometry;
  hemRingGeo: THREE.TorusGeometry;
  waistSashGeo: THREE.TorusGeometry;
  stoleGeo: THREE.ConeGeometry;
  torsoGeo: THREE.CylinderGeometry;
  collarGeo: THREE.TorusGeometry;
  broochGeo: THREE.OctahedronGeometry;
  neckGeo: THREE.CylinderGeometry;
  headSkullGeo: THREE.SphereGeometry;
  cheekGeo: THREE.SphereGeometry;
  noseGeo: THREE.CapsuleGeometry;
  lidGeo: THREE.SphereGeometry;
  scleraGeo: THREE.SphereGeometry;
  irisGeo: THREE.SphereGeometry;
  pupilGeo: THREE.SphereGeometry;
  catchGeo: THREE.SphereGeometry;
  browGeo: THREE.TorusGeometry;
  mouthInnerGeo: THREE.SphereGeometry;
  tongueGeo: THREE.SphereGeometry;
  lipUpperGeo: THREE.TorusGeometry;
  lipLowerGeo: THREE.TorusGeometry;
  haloRingGeo: THREE.TorusGeometry;
  haloOuterGeo: THREE.TorusGeometry;
  haloSpikeGeo: THREE.ConeGeometry;
  haloBeamGeo: THREE.CylinderGeometry;
  throatOrbGeo: THREE.SphereGeometry;
  tractTubeGeo: THREE.TubeGeometry;
  cymaticRingGeos: THREE.TorusGeometry[];
  hitGeo: THREE.CylinderGeometry;
  armSleeveGeos: Record<-1 | 1, THREE.TubeGeometry>;
  cuffGeo: THREE.TorusGeometry;
  handGeo: THREE.SphereGeometry;
  hairCapGeo: THREE.SphereGeometry;
  headbandGeo: THREE.TorusGeometry;
  hairLockGeos: THREE.TubeGeometry[];
  wingFeatherGeos: Record<-1 | 1, THREE.ExtrudeGeometry[]>;
  wingSpineGeos: Record<-1 | 1, THREE.TubeGeometry>;
}

let cachedAngelGeos: SharedAngelGeometries | null = null;

function buildWingFeatherSet(side: -1 | 1): THREE.ExtrudeGeometry[] {
  const extrudeSettings = {
    steps: 1,
    depth: 0.018,
    bevelEnabled: true,
    bevelThickness: 0.008,
    bevelSize: 0.008,
    bevelSegments: 2,
  };
  const list: THREE.ExtrudeGeometry[] = [];
  for (let f = 0; f < 10; f++) {
    const t = f / 9;
    const len = 1.02 - t * 0.56;
    const width = 0.115 - t * 0.032;

    const shape = new THREE.Shape();
    shape.moveTo(0, 0);
    shape.quadraticCurveTo(side * len * 0.55, width * 0.9, side * len, width * 0.15);
    shape.quadraticCurveTo(side * len * 0.65, -width * 0.55, 0, -width * 0.15);
    shape.closePath();

    list.push(new THREE.ExtrudeGeometry(shape, extrudeSettings));
  }
  return list;
}

function buildWingSpineGeo(side: -1 | 1): THREE.TubeGeometry {
  const spineCurve = new THREE.CatmullRomCurve3([
    new THREE.Vector3(0, 0.16, 0.02),
    new THREE.Vector3(side * 0.35, 0.36, 0.03),
    new THREE.Vector3(side * 0.72, 0.44, 0.01),
  ]);
  return new THREE.TubeGeometry(spineCurve, 10, 0.018, 8, false);
}

function buildArmSleeveGeo(side: -1 | 1): THREE.TubeGeometry {
  const armCurve = new THREE.CatmullRomCurve3([
    new THREE.Vector3(side * 0.18, 0.14, 0.0),
    new THREE.Vector3(side * 0.26, -0.02, 0.12),
    new THREE.Vector3(side * 0.09, 0.03, 0.25),
  ]);
  return new THREE.TubeGeometry(armCurve, 12, 0.055, 10, false);
}

function getSharedAngelGeometries(): SharedAngelGeometries {
  if (cachedAngelGeos) return cachedAngelGeos;

  const skirtPts = [
    new THREE.Vector2(0.0, 0.0),
    new THREE.Vector2(0.56, 0.0),
    new THREE.Vector2(0.47, 0.26),
    new THREE.Vector2(0.36, 0.60),
    new THREE.Vector2(0.24, 0.96),
    new THREE.Vector2(0.19, 1.06),
  ];
  const skirtGeo = new THREE.LatheGeometry(skirtPts, 32);
  const skPos = skirtGeo.attributes.position as THREE.BufferAttribute;
  for (let i = 0; i < skPos.count; i++) {
    const x = skPos.getX(i);
    const y = skPos.getY(i);
    const z = skPos.getZ(i);
    const r = Math.hypot(x, z);
    if (r > 0.15 && y < 0.95) {
      const angle = Math.atan2(z, x);
      const pleat = 1 + Math.sin(angle * 10) * 0.055 * (1 - y / 1.1);
      skPos.setX(i, x * pleat);
      skPos.setZ(i, z * pleat);
    }
  }
  skirtGeo.computeVertexNormals();

  const tractCurve = new THREE.CatmullRomCurve3([
    new THREE.Vector3(0, -0.22, -0.02),
    new THREE.Vector3(0, -0.05, 0.02),
    new THREE.Vector3(0, 0.10, 0.06),
    new THREE.Vector3(0, 0.14, 0.16),
  ]);

  const hairLockGeos: THREE.TubeGeometry[] = [];
  for (let i = -3; i <= 3; i++) {
    const ang = i * 0.34;
    const startX = Math.sin(ang) * 0.16;
    const startZ = -0.05 - Math.cos(ang) * 0.12;
    const wave = (i % 2 === 0 ? 1 : -1) * 0.04;
    const lockCurve = new THREE.CatmullRomCurve3([
      new THREE.Vector3(startX, 0.08, startZ),
      new THREE.Vector3(startX * 1.25 + wave, -0.08, startZ - 0.04),
      new THREE.Vector3(startX * 1.38 - wave, -0.25, startZ + 0.01),
    ]);
    hairLockGeos.push(new THREE.TubeGeometry(lockCurve, 12, 0.044, 8, false));
  }

  cachedAngelGeos = {
    selGeo: new THREE.RingGeometry(0.56, 0.72, 48),
    skirtGeo,
    hemRingGeo: new THREE.TorusGeometry(0.52, 0.018, 12, 36),
    waistSashGeo: new THREE.TorusGeometry(0.215, 0.026, 12, 32),
    stoleGeo: new THREE.ConeGeometry(0.21, 0.95, 16, 1, false, -0.5, 1.0),
    torsoGeo: new THREE.CylinderGeometry(0.165, 0.215, 0.38, 22),
    collarGeo: new THREE.TorusGeometry(0.155, 0.03, 12, 28),
    broochGeo: new THREE.OctahedronGeometry(0.044, 0),
    neckGeo: new THREE.CylinderGeometry(0.068, 0.088, 0.15, 16),
    headSkullGeo: new THREE.SphereGeometry(0.205, 28, 24),
    cheekGeo: new THREE.SphereGeometry(0.048, 12, 12),
    noseGeo: new THREE.CapsuleGeometry(0.015, 0.048, 6, 10),
    lidGeo: new THREE.SphereGeometry(0.036, 16, 12, 0, Math.PI * 2, 0, Math.PI * 0.56),
    scleraGeo: new THREE.SphereGeometry(0.032, 16, 14),
    irisGeo: new THREE.SphereGeometry(0.019, 14, 12),
    pupilGeo: new THREE.SphereGeometry(0.011, 12, 10),
    catchGeo: new THREE.SphereGeometry(0.005, 8, 8),
    browGeo: new THREE.TorusGeometry(0.036, 0.006, 8, 16, Math.PI * 0.65),
    mouthInnerGeo: new THREE.SphereGeometry(0.038, 16, 12),
    tongueGeo: new THREE.SphereGeometry(0.022, 12, 10),
    lipUpperGeo: new THREE.TorusGeometry(0.028, 0.0075, 10, 18, Math.PI),
    lipLowerGeo: new THREE.TorusGeometry(0.027, 0.008, 10, 18, Math.PI),
    haloRingGeo: new THREE.TorusGeometry(0.245, 0.018, 14, 48),
    haloOuterGeo: new THREE.TorusGeometry(0.31, 0.009, 10, 48),
    haloSpikeGeo: new THREE.ConeGeometry(0.013, 0.095, 6),
    haloBeamGeo: new THREE.CylinderGeometry(0.21, 0.42, 2.2, 24, 1, true),
    throatOrbGeo: new THREE.SphereGeometry(0.085, 16, 14),
    tractTubeGeo: new THREE.TubeGeometry(tractCurve, 22, 0.048, 12, false),
    cymaticRingGeos: [0, 1, 2].map((r) => new THREE.TorusGeometry(0.11 + r * 0.06, 0.008, 8, 32)),
    hitGeo: new THREE.CylinderGeometry(0.68, 0.72, 2.25, 12),
    armSleeveGeos: { '-1': buildArmSleeveGeo(-1), 1: buildArmSleeveGeo(1) },
    cuffGeo: new THREE.TorusGeometry(0.056, 0.01, 8, 16),
    handGeo: new THREE.SphereGeometry(0.038, 12, 10),
    hairCapGeo: new THREE.SphereGeometry(0.215, 22, 16, 0, Math.PI * 2, 0, Math.PI * 0.64),
    headbandGeo: new THREE.TorusGeometry(0.195, 0.014, 10, 30),
    hairLockGeos,
    wingFeatherGeos: { '-1': buildWingFeatherSet(-1), 1: buildWingFeatherSet(1) },
    wingSpineGeos: { '-1': buildWingSpineGeo(-1), 1: buildWingSpineGeo(1) },
  };
  return cachedAngelGeos;
}

export class AngelMesh3D {
  readonly group = new THREE.Group();
  readonly hitMesh: THREE.Mesh;
  readonly index: number;
  readonly config: AngelConfig;

  private bodyGroup = new THREE.Group();
  private chestGroup = new THREE.Group();
  private headGroup = new THREE.Group();
  private jawGroup = new THREE.Group();
  private mouthInner: THREE.Mesh;
  private lipUpper: THREE.Mesh;
  private lipLower: THREE.Mesh;
  private tongueMesh: THREE.Mesh;
  private leftWing = new THREE.Group();
  private rightWing = new THREE.Group();
  private haloGroup = new THREE.Group();
  private haloRing: THREE.Mesh;
  private haloOuter: THREE.Mesh;
  private haloBeam: THREE.Mesh;
  private selectionRing: THREE.Mesh;

  private leftLidGroup = new THREE.Group();
  private rightLidGroup = new THREE.Group();
  private leftBrow: THREE.Mesh;
  private rightBrow: THREE.Mesh;

  private robeMat: THREE.MeshPhysicalMaterial;
  private wingMat: THREE.MeshPhysicalMaterial;
  private goldMat: THREE.MeshPhysicalMaterial;
  private auraLight: THREE.PointLight | null = null;

  // Frosty breath-trouble mist particles
  private mistPoints: THREE.Points;
  private mistPositions: Float32Array;
  private mistVel: { x: number; y: number; z: number; life: number; maxLife: number }[] = [];
  private mistSpawnTimer = 0;
  private mistActive = false;

  // Scratch colors to avoid per-frame allocations
  private readonly accentColorObj: THREE.Color;
  private readonly sleepingHaloColor = new THREE.Color(0x64748b);
  private readonly tunedHaloColor = new THREE.Color(0xffef9e);
  private readonly troubleTintColor = new THREE.Color(0xfca5a5);
  private readonly tmpHaloColor = new THREE.Color();
  private readonly tmpTractColor = new THREE.Color();

  // Vocal tract 3D holographic aura (ribbon + resonance orb + cymatic vowel rings)
  private tractGroup = new THREE.Group();
  private tractMesh: THREE.Mesh;
  private tractMat: THREE.MeshBasicMaterial;
  private throatOrb: THREE.Mesh;
  private throatOrbMat: THREE.MeshBasicMaterial;
  private cymaticRings: THREE.Mesh[] = [];
  private showTract = false;

  private animPhase: number;
  private blinkTimer = 1.5;
  private selected = false;
  private muted = false;
  private awake = false;
  private awakeMix = 0; // 0 = sleeping, 1 = wide awake
  private harmonyProximity = 0;
  private celebrationBoost = 0;

  constructor(config: AngelConfig, enablePointLight: boolean) {
    this.config = config;
    this.index = config.index;
    this.animPhase = config.index * 1.65;
    this.blinkTimer = 1.8 + config.index * 0.9;
    this.accentColorObj = new THREE.Color(config.accentColor);

    const geos = getSharedAngelGeometries();

    this.group.position.set(config.stageX, 0, config.stageZ);
    this.group.scale.setScalar(config.heightScale);
    this.group.userData.angelIndex = config.index;
    this.group.rotation.y = -config.stageX * 0.14;

    const brocadeBump = getSilkBrocadeBumpTexture();

    // Rich silk-brocade vestment material
    this.robeMat = new THREE.MeshPhysicalMaterial({
      color: new THREE.Color(config.robeColor),
      bumpMap: brocadeBump,
      bumpScale: 0.015,
      roughness: 0.38,
      metalness: 0.12,
      sheen: 0.72,
      sheenRoughness: 0.45,
      sheenColor: new THREE.Color(config.accentColor),
      clearcoat: 0.14,
      emissive: new THREE.Color(config.colorHex),
      emissiveIntensity: 0.06,
    });

    // Iridescent feathered wing material
    this.wingMat = new THREE.MeshPhysicalMaterial({
      color: new THREE.Color(0xf8fbff),
      roughness: 0.34,
      metalness: 0.06,
      sheen: 0.85,
      sheenColor: new THREE.Color(0xdbeafe),
      iridescence: 0.38,
      iridescenceIOR: 1.35,
      emissive: new THREE.Color(config.colorHex),
      emissiveIntensity: 0.08,
      side: THREE.DoubleSide,
    });

    // Brushed 24k cathedral gold filigree
    this.goldMat = new THREE.MeshPhysicalMaterial({
      color: new THREE.Color(config.accentColor),
      roughness: 0.22,
      metalness: 0.92,
      clearcoat: 0.45,
      emissive: new THREE.Color(0xf59e0b),
      emissiveIntensity: 0.12,
    });

    // Translucent porcelain skin
    const skinMat = new THREE.MeshPhysicalMaterial({
      color: new THREE.Color(0xffe7d6),
      roughness: 0.36,
      metalness: 0.0,
      clearcoat: 0.22,
      clearcoatRoughness: 0.55,
      sheen: 0.35,
      sheenColor: new THREE.Color(0xffb4a2),
    });

    const hairPalette = [0x4a3525, 0x8d5b34, 0x2c1f2e, 0xe8c474];
    const hairMat = new THREE.MeshPhysicalMaterial({
      color: new THREE.Color(hairPalette[config.index % hairPalette.length]),
      roughness: 0.34,
      metalness: 0.15,
      sheen: 0.75,
      sheenColor: new THREE.Color(config.accentColor),
    });

    const innerRobeMat = new THREE.MeshPhysicalMaterial({
      color: new THREE.Color(0xf8f5ee),
      bumpMap: brocadeBump,
      bumpScale: 0.01,
      roughness: 0.5,
      sheen: 0.55,
      sheenColor: new THREE.Color(0xfde68a),
    });

    this.group.add(this.bodyGroup);

    // 1. Selection & Awakening Floor Pedestal Ring
    const selMat = new THREE.MeshBasicMaterial({
      color: new THREE.Color(config.colorHex),
      transparent: true,
      opacity: 0.22,
      side: THREE.DoubleSide,
    });
    this.selectionRing = new THREE.Mesh(geos.selGeo, selMat);
    this.selectionRing.rotation.x = -Math.PI / 2;
    this.selectionRing.position.y = 0.025;
    this.group.add(this.selectionRing);

    // 2. Sculpted Fluted Robe Skirt (lathed drapery pleats + layered stole)
    const skirt = new THREE.Mesh(geos.skirtGeo, this.robeMat);
    skirt.castShadow = true;
    skirt.receiveShadow = true;
    this.bodyGroup.add(skirt);

    // Golden embroidered sash hem & belted waist
    const hemRing = new THREE.Mesh(geos.hemRingGeo, this.goldMat);
    hemRing.rotation.x = Math.PI / 2;
    hemRing.position.y = 0.02;
    this.bodyGroup.add(hemRing);

    const waistSash = new THREE.Mesh(geos.waistSashGeo, this.goldMat);
    waistSash.rotation.x = Math.PI / 2;
    waistSash.position.y = 0.96;
    this.bodyGroup.add(waistSash);

    // Sculpted Ivory Surplice / Front Altar Stole
    const stole = new THREE.Mesh(geos.stoleGeo, innerRobeMat);
    stole.position.set(0, 0.56, 0.045);
    stole.scale.set(0.85, 1.0, 1.08);
    this.bodyGroup.add(stole);

    // 3. Chest Group (expands/breathes with lung telemetry)
    this.chestGroup.position.set(0, 1.16, 0);
    this.bodyGroup.add(this.chestGroup);

    const torso = new THREE.Mesh(geos.torsoGeo, this.robeMat);
    torso.castShadow = true;
    this.chestGroup.add(torso);

    // Golden Mantle Collar + Christmas Star Medallion on Breastplate
    const collar = new THREE.Mesh(geos.collarGeo, this.goldMat);
    collar.rotation.x = Math.PI / 2;
    collar.position.y = 0.175;
    this.chestGroup.add(collar);

    const brooch = new THREE.Mesh(geos.broochGeo, this.goldMat);
    brooch.position.set(0, 0.08, 0.175);
    brooch.scale.set(1, 1.35, 0.45);
    this.chestGroup.add(brooch);

    // Graceful Praying Arms & Hands
    this.buildArms(innerRobeMat, skinMat, geos);

    // 4. Layered Sculpted Feathered Wings (ExtrudeGeometry blades)
    this.leftWing.position.set(-0.14, 1.29, -0.14);
    this.rightWing.position.set(0.14, 1.29, -0.14);
    this.bodyGroup.add(this.leftWing, this.rightWing);
    this.buildDetailedWing(this.leftWing, -1, geos);
    this.buildDetailedWing(this.rightWing, 1, geos);

    // 5. Detailed Head, Face, Eyes & Flowing Hair
    this.headGroup.position.set(0, 1.54, 0);
    this.bodyGroup.add(this.headGroup);

    const neck = new THREE.Mesh(geos.neckGeo, skinMat);
    neck.position.set(0, -0.14, 0);
    this.headGroup.add(neck);

    const headSkull = new THREE.Mesh(geos.headSkullGeo, skinMat);
    headSkull.scale.set(0.92, 1.06, 0.96);
    headSkull.castShadow = true;
    this.headGroup.add(headSkull);

    // Delicate Cheek Rosiness & Sculpted Nose
    const blushMat = new THREE.MeshBasicMaterial({
      color: new THREE.Color(0xfca5a5),
      transparent: true,
      opacity: 0.25,
    });
    for (const side of [-1, 1]) {
      const cheek = new THREE.Mesh(geos.cheekGeo, blushMat);
      cheek.scale.set(1.2, 0.75, 0.5);
      cheek.position.set(side * 0.098, -0.025, 0.165);
      this.headGroup.add(cheek);
    }

    const noseBridge = new THREE.Mesh(geos.noseGeo, skinMat);
    noseBridge.position.set(0, -0.005, 0.198);
    noseBridge.rotation.x = -0.22;
    this.headGroup.add(noseBridge);

    // Expressive Detailed Eyes (Sclera + Colored Iris + Pupil + Catchlight + Eyelids + Brows)
    const irisColors = [0x38bdf8, 0x60a5fa, 0xa78bfa, 0x34d399];
    const scleraMat = new THREE.MeshBasicMaterial({ color: 0xf8fafc });
    const irisMat = new THREE.MeshPhysicalMaterial({
      color: new THREE.Color(irisColors[config.index % irisColors.length]),
      roughness: 0.12,
      clearcoat: 1.0,
    });
    const pupilMat = new THREE.MeshBasicMaterial({ color: 0x090d16 });
    const catchMat = new THREE.MeshBasicMaterial({ color: 0xffffff });
    const lidMat = new THREE.MeshPhysicalMaterial({
      color: new THREE.Color(0xf6d4c0),
      roughness: 0.42,
      side: THREE.DoubleSide,
    });
    const browMat = new THREE.MeshStandardMaterial({
      color: hairMat.color.clone().multiplyScalar(0.85),
      roughness: 0.6,
    });

    const buildEye = (side: -1 | 1, lidGroup: THREE.Group) => {
      const socket = new THREE.Group();
      socket.position.set(side * 0.072, 0.038, 0.168);
      socket.rotation.y = side * 0.22;

      const sclera = new THREE.Mesh(geos.scleraGeo, scleraMat);
      sclera.scale.set(1.05, 0.9, 0.72);
      socket.add(sclera);

      const iris = new THREE.Mesh(geos.irisGeo, irisMat);
      iris.position.z = 0.016;
      iris.scale.set(1, 1, 0.5);
      socket.add(iris);

      const pupil = new THREE.Mesh(geos.pupilGeo, pupilMat);
      pupil.position.z = 0.022;
      pupil.scale.set(1, 1, 0.45);
      socket.add(pupil);

      const catchlight = new THREE.Mesh(geos.catchGeo, catchMat);
      catchlight.position.set(0.006, 0.007, 0.026);
      socket.add(catchlight);

      const lid = new THREE.Mesh(geos.lidGeo, lidMat);
      lid.scale.set(1.06, 0.98, 0.85);
      lidGroup.add(lid);
      lidGroup.rotation.x = -Math.PI * 0.42; // starts awake position, lerped in update()
      socket.add(lidGroup);

      this.headGroup.add(socket);
    };

    buildEye(-1, this.leftLidGroup);
    buildEye(1, this.rightLidGroup);

    this.leftBrow = new THREE.Mesh(geos.browGeo, browMat);
    this.leftBrow.position.set(-0.074, 0.078, 0.175);
    this.leftBrow.rotation.z = Math.PI * 0.18;
    this.rightBrow = new THREE.Mesh(geos.browGeo, browMat);
    this.rightBrow.position.set(0.074, 0.078, 0.175);
    this.rightBrow.rotation.z = Math.PI * 0.18;
    this.headGroup.add(this.leftBrow, this.rightBrow);

    // Articulated Mouth & Lips (upper/lower lip curves + oral cavity + tongue)
    this.jawGroup.position.set(0, -0.078, 0.186);
    this.headGroup.add(this.jawGroup);

    this.mouthInner = new THREE.Mesh(
      geos.mouthInnerGeo,
      new THREE.MeshBasicMaterial({ color: 0x3b0b19 }),
    );
    this.mouthInner.scale.set(1.0, 0.65, 0.45);
    this.jawGroup.add(this.mouthInner);

    this.tongueMesh = new THREE.Mesh(
      geos.tongueGeo,
      new THREE.MeshStandardMaterial({ color: 0xe17a86, roughness: 0.4 }),
    );
    this.tongueMesh.position.set(0, -0.012, 0.008);
    this.tongueMesh.scale.set(0.9, 0.45, 0.8);
    this.jawGroup.add(this.tongueMesh);

    const lipMat = new THREE.MeshPhysicalMaterial({
      color: new THREE.Color(0xde6d7d),
      roughness: 0.28,
      clearcoat: 0.4,
    });
    this.lipUpper = new THREE.Mesh(geos.lipUpperGeo, lipMat);
    this.lipUpper.position.set(0, 0.01, 0.012);
    this.lipLower = new THREE.Mesh(geos.lipLowerGeo, lipMat);
    this.lipLower.rotation.z = Math.PI;
    this.lipLower.position.set(0, -0.01, 0.012);
    this.jawGroup.add(this.lipUpper, this.lipLower);

    // Sculpted Flowing Hair + Braided Gold Tiara Crown
    this.buildHair(hairMat, geos);

    // 6. Sunburst Filigree Halo
    this.haloGroup.position.set(0, 0.34, -0.035);
    this.headGroup.add(this.haloGroup);

    this.haloRing = new THREE.Mesh(geos.haloRingGeo, this.goldMat);
    this.haloRing.rotation.x = Math.PI / 2 - 0.16;
    this.haloGroup.add(this.haloRing);

    this.haloOuter = new THREE.Mesh(geos.haloOuterGeo, this.goldMat);
    this.haloOuter.rotation.x = Math.PI / 2 - 0.16;
    this.haloGroup.add(this.haloOuter);

    // 8 Delicate Gold Sunburst Spikes inside the halo
    for (let s = 0; s < 8; s++) {
      const ang = (s / 8) * Math.PI * 2;
      const spike = new THREE.Mesh(geos.haloSpikeGeo, this.goldMat);
      const r = 0.285;
      spike.position.set(Math.cos(ang) * r, Math.sin(ang) * 0.04, Math.sin(ang) * r);
      spike.lookAt(Math.cos(ang) * 0.6, 0.08, Math.sin(ang) * 0.6);
      spike.rotateX(Math.PI / 2);
      this.haloGroup.add(spike);
    }

    this.haloBeam = new THREE.Mesh(
      geos.haloBeamGeo,
      new THREE.MeshBasicMaterial({
        color: new THREE.Color(config.colorHex),
        transparent: true,
        opacity: 0.0,
        side: THREE.DoubleSide,
        blending: THREE.AdditiveBlending,
        depthWrite: false,
      }),
    );
    this.haloBeam.position.y = 1.0;
    this.haloBeam.visible = false;
    this.haloGroup.add(this.haloBeam);

    // 7. Soft Radial Mist Particles (cold breathless exhale)
    const mistCount = 34;
    this.mistPositions = new Float32Array(mistCount * 3);
    for (let i = 0; i < mistCount; i++) {
      this.mistPositions[i * 3 + 1] = -20;
      this.mistVel.push({ x: 0, y: 0, z: 0, life: 99, maxLife: 1 });
    }
    const mistGeo = new THREE.BufferGeometry();
    mistGeo.setAttribute('position', new THREE.BufferAttribute(this.mistPositions, 3));
    this.mistPoints = new THREE.Points(
      mistGeo,
      new THREE.PointsMaterial({
        map: getRadialGlowTexture(),
        color: 0xdff2ff,
        size: 0.16,
        transparent: true,
        opacity: 0.65,
        depthWrite: false,
        blending: THREE.AdditiveBlending,
      }),
    );
    this.mistPoints.visible = false;
    this.headGroup.add(this.mistPoints);

    // 8. 3D Vocal Tract Resonance Aura (throat core orb + midsagittal ribbon + cymatic vowel rings)
    this.tractGroup.position.set(0, 1.38, 0.24);
    this.tractGroup.visible = false;
    this.group.add(this.tractGroup);

    this.throatOrbMat = new THREE.MeshBasicMaterial({
      color: new THREE.Color(config.colorHex),
      transparent: true,
      opacity: 0.55,
      blending: THREE.AdditiveBlending,
      depthWrite: false,
    });
    this.throatOrb = new THREE.Mesh(geos.throatOrbGeo, this.throatOrbMat);
    this.tractGroup.add(this.throatOrb);

    this.tractMat = new THREE.MeshBasicMaterial({
      color: new THREE.Color(0x67e8f9),
      transparent: true,
      opacity: 0.78,
      wireframe: true,
    });
    this.tractMesh = new THREE.Mesh(geos.tractTubeGeo, this.tractMat);
    this.tractGroup.add(this.tractMesh);

    for (let r = 0; r < 3; r++) {
      const cRing = new THREE.Mesh(
        geos.cymaticRingGeos[r],
        new THREE.MeshBasicMaterial({
          color: new THREE.Color(config.colorHex),
          transparent: true,
          opacity: 0.45,
          blending: THREE.AdditiveBlending,
          depthWrite: false,
        }),
      );
      cRing.position.set(0, 0.08 + r * 0.09, 0.10 + r * 0.09);
      cRing.rotation.x = 0.25;
      this.cymaticRings.push(cRing);
      this.tractGroup.add(cRing);
    }

    // 9. Angel personal subtle glow light
    if (enablePointLight) {
      this.auraLight = new THREE.PointLight(new THREE.Color(config.colorHex), 0.15, 4.4);
      this.auraLight.position.set(0, 1.5, 0.65);
      this.group.add(this.auraLight);
    }

    // 10. Invisible click hit box for easy touch/mouse selection & wake
    this.hitMesh = new THREE.Mesh(
      geos.hitGeo,
      new THREE.MeshBasicMaterial({ visible: false }),
    );
    this.hitMesh.position.y = 1.08;
    this.hitMesh.userData.angelIndex = config.index;
    this.group.add(this.hitMesh);
  }

  private buildArms(innerRobeMat: THREE.Material, skinMat: THREE.Material, geos: SharedAngelGeometries): void {
    for (const side of [-1, 1] as const) {
      const sleeve = new THREE.Mesh(geos.armSleeveGeos[side], innerRobeMat);
      sleeve.castShadow = true;
      this.chestGroup.add(sleeve);

      const cuff = new THREE.Mesh(geos.cuffGeo, this.goldMat);
      cuff.position.set(side * 0.09, 0.03, 0.245);
      cuff.rotation.y = side * 0.4;
      this.chestGroup.add(cuff);

      const hand = new THREE.Mesh(geos.handGeo, skinMat);
      hand.scale.set(0.7, 1.25, 0.65);
      hand.position.set(side * 0.025, 0.055, 0.275);
      hand.rotation.z = side * 0.25;
      this.chestGroup.add(hand);
    }
  }

  private buildHair(hairMat: THREE.Material, geos: SharedAngelGeometries): void {
    const cap = new THREE.Mesh(geos.hairCapGeo, hairMat);
    cap.position.set(0, 0.032, -0.012);
    cap.rotation.x = -0.18;
    this.headGroup.add(cap);

    // Braided Golden Hair Band
    const headband = new THREE.Mesh(geos.headbandGeo, this.goldMat);
    headband.position.set(0, 0.08, 0.01);
    headband.rotation.x = Math.PI * 0.42;
    this.headGroup.add(headband);

    // Sculpted side locks & cascading curls
    for (let i = 0; i < geos.hairLockGeos.length; i++) {
      const lock = new THREE.Mesh(geos.hairLockGeos[i], hairMat);
      this.headGroup.add(lock);
    }
  }

  private buildDetailedWing(parent: THREE.Group, side: -1 | 1, geos: SharedAngelGeometries): void {
    const feathers = geos.wingFeatherGeos[side];
    for (let f = 0; f < feathers.length; f++) {
      const t = f / 9;
      const feather = new THREE.Mesh(feathers[f], this.wingMat);
      feather.position.set(side * 0.02, 0.18 - t * 0.34, -t * 0.03);
      feather.rotation.z = side * (0.48 - t * 1.08);
      feather.rotation.y = side * (0.08 + t * 0.08);
      feather.castShadow = true;
      parent.add(feather);
    }

    // Gold Wing Covert Spine
    const spine = new THREE.Mesh(geos.wingSpineGeos[side], this.goldMat);
    parent.add(spine);
  }

  setSelected(selected: boolean): void {
    this.selected = selected;
  }

  setMuted(muted: boolean): void {
    this.muted = muted;
  }

  setAwake(awake: boolean): void {
    this.awake = awake;
  }

  setShowTract(show: boolean): void {
    this.showTract = show;
    this.tractGroup.visible = show;
  }

  setHarmonyProximity(proximity: number): void {
    this.harmonyProximity = Math.max(0, Math.min(1, proximity));
  }

  triggerCelebration(strength = 1): void {
    this.celebrationBoost = Math.max(this.celebrationBoost, strength);
  }

  update(
    dt: number,
    time: number,
    state: AngelComputedState,
    tele: AngelTelemetry | undefined,
    deviationCents: number,
  ): void {
    this.animPhase += dt;
    this.celebrationBoost = Math.max(0, this.celebrationBoost - dt * 0.45);

    // Smoothly blend between Sleeping (0) and Awake (1)
    const targetAwake = this.awake ? 1.0 : 0.0;
    this.awakeMix += (targetAwake - this.awakeMix) * Math.min(1, dt * 6.5);

    const isSilent = !this.awake || this.muted;
    const rms = isSilent ? 0 : Math.min(1, (tele?.outRms ?? 0.06) * 14) * this.awakeMix;
    const pLung = isSilent ? 0 : Math.min(1.4, (tele?.pLung ?? 0.4) / 10000) * this.awakeMix;
    const health = state.vocalHealth;
    const isTuned = !isSilent && Math.abs(deviationCents) < 25 && health > 0.72;

    // Gentle hover when awake, rested low float when sleeping
    const trouble = state.breathTrouble;
    const shiver = !isSilent && trouble > 0.2 ? Math.sin(time * 28 + this.index) * 0.012 * trouble : 0;
    const sleepY = 0.05 + Math.sin(time * 0.9 + this.animPhase) * 0.012;
    const awakeY = 0.18 + Math.sin(time * 1.9 + this.animPhase) * (0.032 + this.celebrationBoost * 0.055);
    this.bodyGroup.position.y = THREE.MathUtils.lerp(sleepY, awakeY, this.awakeMix);
    this.bodyGroup.position.x = shiver;

    // Chest breathing expansion
    const sleepBreath = 1.0 + Math.sin(time * 1.1 + this.animPhase) * 0.012;
    const singBreath = 1.0 + pLung * 0.06 + Math.sin(time * 3.0 + this.animPhase) * 0.018;
    const chestScale = THREE.MathUtils.lerp(sleepBreath, singBreath, this.awakeMix);
    this.chestGroup.scale.set(chestScale, 1.0 + pLung * 0.03, chestScale);

    // Wings: gently folded backward when sleeping, gracefully sweeping while singing
    const sleepAngle = 0.72;
    const flapSpeed = 2.6 + this.celebrationBoost * 3.5;
    const flapAmp = isSilent ? 0.03 : 0.12 + rms * 0.16 + this.celebrationBoost * 0.25;
    const awakeFlap = 0.24 + Math.sin(time * flapSpeed + this.animPhase) * flapAmp;
    const finalWingAngle = THREE.MathUtils.lerp(sleepAngle, awakeFlap, this.awakeMix);
    this.leftWing.rotation.y = finalWingAngle;
    this.rightWing.rotation.y = -finalWingAngle;

    // Articulated Mouth, Lips & Tongue driven by Chimera articulators
    const jawVal = tele?.artic?.[0] ?? state.artic.jaw ?? 0.6;
    const lipApVal = tele?.artic?.[7] ?? state.artic.lipAp ?? 0.7;
    const lipProtVal = tele?.artic?.[8] ?? state.artic.lipProt ?? 0.2;
    const lipWidthVal = tele?.artic?.[9] ?? state.artic.lipWidth ?? 0.5;

    const singMouthY = Math.max(0.24, Math.min(2.15, 0.28 + lipApVal * 0.78 + jawVal * 0.24));
    const mouthOpenY = THREE.MathUtils.lerp(0.12, isSilent ? 0.14 : singMouthY, this.awakeMix);
    const mouthWidthX = THREE.MathUtils.lerp(0.85, Math.max(0.55, Math.min(1.65, 0.65 + lipWidthVal * 0.9)), this.awakeMix);
    const lipZ = 0.184 + Math.max(0, lipProtVal) * 0.022;

    this.jawGroup.position.set(0, -0.076 - jawVal * 0.012 * this.awakeMix, lipZ);
    this.mouthInner.scale.set(mouthWidthX * 0.85, mouthOpenY * 0.7, 0.45);
    this.lipUpper.position.y = 0.008 + mouthOpenY * 0.007;
    this.lipLower.position.y = -0.008 - mouthOpenY * 0.007;
    this.tongueMesh.visible = mouthOpenY > 0.35;

    // Eyelids (closed serenely when sleeping, natural periodic blinks when singing)
    this.blinkTimer -= dt;
    let isBlinking = false;
    if (this.blinkTimer <= 0) {
      isBlinking = this.blinkTimer > -0.14;
      if (this.blinkTimer <= -0.14) {
        this.blinkTimer = 2.6 + Math.random() * 3.2;
      }
    }
    const squintTarget = !this.awake
      ? 0.05 // softly closed asleep
      : isBlinking
        ? 0.08
        : trouble > 0.45 && Math.sin(time * 7 + this.index) > 0.5
          ? 0.38
          : -Math.PI * 0.42;
    this.leftLidGroup.rotation.x += (squintTarget - this.leftLidGroup.rotation.x) * Math.min(1, dt * 16);
    this.rightLidGroup.rotation.x += (squintTarget - this.rightLidGroup.rotation.x) * Math.min(1, dt * 16);

    const browOffsetY = 0.078 + (this.awake ? rms * 0.008 : -0.006);
    this.leftBrow.position.y = browOffsetY;
    this.rightBrow.position.y = browOffsetY;

    // Head pose (peaceful downward bow while sleeping; expressive phrase sway when awake)
    const targetRotX = THREE.MathUtils.lerp(
      0.24,
      isSilent ? 0.10 : -0.04 + Math.sin(time * 1.1 + this.animPhase) * 0.035,
      this.awakeMix,
    );
    const targetRotZ = !isSilent && trouble > 0.25
      ? Math.sin(time * 5.2 + this.index) * 0.085 * trouble
      : Math.sin(time * 1.2 + this.animPhase) * 0.035 * this.awakeMix;
    this.headGroup.rotation.x += (targetRotX - this.headGroup.rotation.x) * Math.min(1, dt * 6);
    this.headGroup.rotation.z += (targetRotZ - this.headGroup.rotation.z) * Math.min(1, dt * 6);

    // Halo orientation + luminance response
    const pitchWobble = this.awake ? (1 - state.graceHealth) * 0.32 + (1 - health) * 0.22 : 0.04;
    const targetTiltZ = pitchWobble * Math.sin(time * 4.5 + this.index * 2.1);
    const targetTiltX = pitchWobble * Math.cos(time * 3.7 + this.index);
    this.haloGroup.rotation.z += (targetTiltZ - this.haloGroup.rotation.z) * Math.min(1, dt * 8);
    this.haloGroup.rotation.x += (targetTiltX - this.haloGroup.rotation.x) * Math.min(1, dt * 8);
    this.haloOuter.rotation.z = time * 0.25;

    const haloColor = this.tmpHaloColor;
    if (!this.awake) {
      haloColor.copy(this.sleepingHaloColor);
    } else if (isTuned) {
      haloColor.copy(this.tunedHaloColor);
    } else {
      haloColor.copy(this.accentColorObj).lerp(this.troubleTintColor, Math.max(0, 0.7 - health));
    }

    this.goldMat.emissive.copy(haloColor);
    const proxGlow = this.harmonyProximity * 0.25;
    this.goldMat.emissiveIntensity = THREE.MathUtils.lerp(
      0.03,
      0.16 + (isTuned ? 0.32 : 0) + rms * 0.22 + this.celebrationBoost * 0.35 + proxGlow,
      this.awakeMix,
    );

    const beamMat = this.haloBeam.material as THREE.MeshBasicMaterial;
    const beamOpacity = Math.min(
      0.18,
      ((isTuned ? 0.06 : 0.01) + this.celebrationBoost * 0.10 + proxGlow * 0.14) * this.awakeMix,
    );
    beamMat.opacity = beamOpacity;
    beamMat.color.copy(haloColor);
    this.haloBeam.visible = beamOpacity > 0.003;

    // Robe & wings subtle glow with harmony proximity + awakening (keeps feathers crisp)
    this.robeMat.emissiveIntensity = THREE.MathUtils.lerp(
      0.01,
      0.04 + (isTuned ? 0.10 : 0) + this.celebrationBoost * 0.14 + proxGlow * 0.14,
      this.awakeMix,
    );
    this.wingMat.emissiveIntensity = THREE.MathUtils.lerp(
      0.005,
      0.04 + rms * 0.08 + this.celebrationBoost * 0.12 + proxGlow * 0.14,
      this.awakeMix,
    );

    // Selection ring highlight
    const selMat = this.selectionRing.material as THREE.MeshBasicMaterial;
    const targetRingOpacity = this.selected ? 0.85 : this.awake ? 0.28 + proxGlow * 0.25 : 0.10;
    selMat.opacity += (targetRingOpacity - selMat.opacity) * Math.min(1, dt * 10);
    this.selectionRing.scale.setScalar(this.selected ? 1.08 + Math.sin(time * 4) * 0.05 : 1.0);

    // Aura point light
    if (this.auraLight) {
      this.auraLight.intensity = THREE.MathUtils.lerp(
        0.04,
        0.22 + rms * 0.55 + (isTuned ? 0.45 : 0) + this.celebrationBoost * 1.15 + proxGlow * 0.65,
        this.awakeMix,
      );
    }

    // Cold Breath Mist Particles when awake & out of breath
    if (!isSilent && trouble > 0.28) {
      this.mistSpawnTimer += dt * (4 + trouble * 12);
      while (this.mistSpawnTimer >= 1) {
        this.mistSpawnTimer -= 1;
        this.spawnBreathMist(trouble);
      }
    }
    this.updateBreathMist(dt);

    // 3D Vocal Tract Resonance Aura animation (rings expand cleanly on open vowels & steady breath)
    if (this.showTract) {
      const lipFactor = 0.8 + lipApVal * 0.55;
      this.tractMesh.scale.set(lipFactor, 1, 0.85 + jawVal * 0.35);
      const col = this.tmpTractColor.setHSL(
        health > 0.72 ? 0.14 : THREE.MathUtils.lerp(0.55, 0.12, health),
        0.9,
        0.64,
      );
      this.tractMat.color.copy(col);
      this.throatOrbMat.color.copy(col);
      this.throatOrbMat.opacity = isSilent ? 0.12 : 0.35 + rms * 0.55;
      this.throatOrb.scale.setScalar(0.85 + pLung * 0.45 + Math.sin(time * 7) * 0.08);

      for (let idx = 0; idx < this.cymaticRings.length; idx++) {
        const ring = this.cymaticRings[idx];
        const phase = (time * 1.6 + idx * 0.33) % 1;
        const m = ring.material as THREE.MeshBasicMaterial;
        m.color.copy(col);
        m.opacity = isSilent ? 0.04 : (1 - phase) * (0.48 + rms * 0.4);
        ring.position.z = 0.10 + phase * 0.48;
        ring.scale.setScalar(0.85 + lipWidthVal * 0.35 + phase * 0.55);
      }
    }
  }

  private spawnBreathMist(trouble: number): void {
    for (let i = 0; i < this.mistVel.length; i++) {
      const v = this.mistVel[i];
      if (v.life >= v.maxLife) {
        v.life = 0;
        v.maxLife = 0.85 + Math.random() * 0.55;
        v.x = (Math.random() - 0.5) * 0.16;
        v.y = 0.08 + Math.random() * 0.18;
        v.z = 0.25 + trouble * 0.32;
        this.mistPositions[i * 3] = (Math.random() - 0.5) * 0.05;
        this.mistPositions[i * 3 + 1] = -0.07;
        this.mistPositions[i * 3 + 2] = 0.23;
        this.mistActive = true;
        this.mistPoints.visible = true;
        break;
      }
    }
  }

  private updateBreathMist(dt: number): void {
    if (!this.mistActive) return;
    let anyAlive = false;
    for (let i = 0; i < this.mistVel.length; i++) {
      const v = this.mistVel[i];
      if (v.life < v.maxLife) {
        v.life += dt;
        if (v.life < v.maxLife) anyAlive = true;
        this.mistPositions[i * 3] += v.x * dt;
        this.mistPositions[i * 3 + 1] += v.y * dt;
        this.mistPositions[i * 3 + 2] += v.z * dt;
      } else {
        this.mistPositions[i * 3 + 1] = -20;
      }
    }
    (this.mistPoints.geometry.attributes.position as THREE.BufferAttribute).needsUpdate = true;
    if (!anyAlive) {
      this.mistActive = false;
      this.mistPoints.visible = false;
    }
  }
}
