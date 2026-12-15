import { deflateSync, crc32 } from "node:zlib";
import { writeFileSync } from "node:fs";
import { strict as assert } from "node:assert";

const ink = "192544", pupil = "13192d", deep = "294699", navy = "2465bf";
const blue = "2e94ef", sky = "54cafa", light = "a7efff", white = "fffdf5";
const ice = "dbf4ff", shade = "9ac6e3", gold = "ffb933", sun = "ffe886";
const orange = "e4721a", rose = "ff9c93", crimson = "ab284e", red = "ff5456";
const plum = "4c2040", coal = "36436b", steel = "607ba0", mint = "60efc5";
const { round, abs, sin, cos, PI } = Math;

function canvas(w, h) {
  const pixels = Array.from({ length: h }, () => Array(w).fill(null));
  function dot(x, y, color) {
    assert.ok(x >= 0 && x < w && y >= 0 && y < h, `outside ${x} ${y}`);
    pixels[y][x] = color;
  }
  function box(x, y, width, height, color) {
    for (let j = y; j < y + height; j++)
      for (let i = x; i < x + width; i++) dot(i, j, color);
  }
  function oval(cx, cy, rx, ry, color) {
    for (let j = -ry; j <= ry; j++) {
      const r = Math.floor((rx + .44) * Math.sqrt(1 - (j / (ry + .44)) ** 2));
      box(cx - r, cy + j, 2 * r + 1, 1, color);
    }
  }
  function line(color, x, y, ...points) {
    for (let i = 0; i < points.length; i += 2) {
      const a = points[i], b = points[i + 1], n = Math.max(abs(a - x), abs(b - y), 1);
      for (let j = 0; j <= n; j++) dot(x + round((a - x) * j / n), y + round((b - y) * j / n), color);
      x = a;
      y = b;
    }
  }
  function stamp(x, y, palette, rows, flip = false) {
    rows.forEach((s, j) => [...s].forEach((key, i) => {
      if (key !== ".") dot(x + (flip ? -i : i), y + j, palette[key]);
    }));
  }
  return { dot, box, oval, line, stamp, pixels };
}

function frame(row, col, portrait = false) {
  const { dot, box, oval, line, stamp, pixels } = canvas(48, 52);
  const cycle = steps => steps[col % steps.length];
  const flying = row === 1 || row === 2;
  const wave = row === 3, jump = row === 4, error = row === 5;
  const ask = row === 6, work = row === 7, done = row === 8;
  const angle = ((row - 9) * 8 + col) * PI / 8;
  const dx = row >= 9 ? sin(angle) : flying ? 1 : ask ? .65 : 0;
  const dy = row >= 9 ? -cos(angle) : ask ? -.75 : work ? .72 : error ? .48 : 0;
  const lift = flying ? cycle([2,4,6,5,3,2,1,1]) : jump ? cycle([0,4,8,6,0]) :
    done ? cycle([0,1,4,3,1,0]) : 0;
  const bob = row === 0 ? cycle([0,-1,-1,0,1,0]) : wave ? cycle([0,-1,0,1]) :
    error ? cycle([0,0,1,2,2,1,1,1]) : ask ? cycle([1,0,-1,-1,0,1]) :
    work ? cycle([1,0,0,1,0,0]) : jump && !lift ? 2 : 0;
  const x = 24 + (error ? cycle([0,-2,2,-1,1,0,0,0]) : 0);
  const base = 46 - lift;
  const y = base - 11 + Math.min(bob, 1);
  const hx = x + round(2.4 * dx), hy = base - 22 + bob + round(1.6 * dy);
  const faceX = hx + round(2.6 * dx), faceY = hy + round(2 * dy);
  const blink = row === 0 && col === 2 || ask && col === 5;
  const grin = done || wave || jump && lift > 0;
  const feather = { "#": ink, b: blue, n: navy, d: deep, s: sky, w: light };

  oval(24, 48, 14 - lift, 1, "07163345");
  stamp(x - 20, y, feather, [
    ".####", "#ssbb###", "#bbbbbnn##", ".#bbbbnnnn##", "..##bnnnndd#", "....#######"
  ]);
  for (const sign of [-1, 1]) {
    const footY = base + (flying ? cycle([0,1,2,1,0,-1,-1,0]) * sign : 0);
    const footX = x + sign * 6 + (flying ? -3 : 0);
    box(footX - 1, footY - 5, 3, 5, ink);
    stamp(footX - sign * 3, footY - 2, { "#": ink, o: orange, y: gold, s: sun },
      ["..####", ".#ysyy##", "#oyyyyyy#", ".#######"], sign < 0);
  }
  const trail = flying ? cycle([0,-1,-2,-1,0,1,2,1]) : 0;
  stamp(x - 21, y - 7 + trail, { "#": plum, r: red, c: crimson, p: rose },
    ["###........###", "#rr########rr#", ".#prrrrrrrrrr#", "..#rrrrrrrrcc#", ".#rrrcccccc##", "#cc########", "###"]);
  oval(x, y + 1, 12, 9, ink);
  oval(x, y + 1, 11, 8, navy);
  oval(x, y, 11, 7, blue);
  oval(x + round(dx * 2), y + 2, 8, 7, shade);
  oval(x + round(dx * 2), y + 1, 8, 6, white);
  oval(x, y - 2, 12, 4, plum);
  oval(x, y - 2, 11, 3, crimson);
  box(x - 7, y - 1, 13, 2, red);
  box(x - 5, y - 1, 4, 1, rose);

  function wing(sign, elevation) {
    const a = x + sign * 10, b = y + 2;
    const tip = a + sign * (elevation > 3 ? 9 : 4);
    const end = b + 3 - elevation;
    for (const [radius, color] of [[4,ink], [3,navy], [2,blue]]) {
      for (let t = 0; t <= 12; t++) {
        const px = round(a + (tip - a) * t / 12);
        const py = round(b + (end - b) * t / 12);
        oval(px, py, radius - Math.floor(t / 7), radius - Math.floor(t / 7), color);
      }
    }
    line(sky, a, b - 2, round((a + tip) / 2), round((b + end) / 2) - 2);
    dot(tip, end - 1, light);
  }
  if (!work) {
    for (const sign of [-1,1]) {
      const elevation = jump ? cycle([1,8,13,8,1]) : flying ? cycle([1,5,10,13,12,8,4,0]) :
        wave && sign > 0 ? cycle([5,12,8,13]) : done && sign < 0 ? cycle([3,5,12,9,6,4]) : 0;
      wing(sign, elevation);
    }
  }

  if (portrait) pixels.forEach(p => p.fill(null));
  const tuftY = hy - 16 + (jump && lift > 5 ? 1 : 0);
  stamp(hx - 6, tuftY, feather, [
    "..####.....", ".#wssb#....", "..#sssb#.###", "...#sssb#ssb#", "....#ssssbb#", "....#sbbbbb#", "....#bbbbb#"
  ]);
  oval(hx, hy, 15, 12, ink);
  oval(hx, hy, 14, 11, navy);
  oval(hx, hy - 1, 14, 10, blue);
  oval(hx - 1, hy - 4, 12, 7, sky);
  box(hx - 2, hy - 12, 5, 3, sky);
  line(light, hx - 10, hy - 6, hx - 7, hy - 9, hx - 4, hy - 9);
  box(hx - 9, hy - 7, 3, 1, light);
  const mask = pixels.map(p => p.slice());
  oval(faceX, faceY + 4, 11, 6, ice);
  for (const sign of [-1, 1]) {
    const eyeX = faceX + sign * 6, eyeY = faceY + 1 + (ask ? -sign : 0);
    oval(eyeX, eyeY + 1, 5, 6, white);
    oval(eyeX + sign * 2, eyeY + 4, 2, 1, rose);
    dot(eyeX + sign * 3, eyeY + 4, "ffccc0");
    const px = eyeX + round(dx * 1.4), py = eyeY + round(dy * 1.6);
    if (blink) {
      box(eyeX - 2, eyeY + 1, 5, 1, pupil);
    } else if (grin) {
      stamp(eyeX - 2, eyeY - 1, {"#": pupil}, [".###.", "#####", "##.##"]);
    } else if (error) {
      stamp(eyeX - sign * 2, eyeY - 2, {"#": pupil}, [
        "....#", "..###", "####.", "..###", "....#"
      ], sign < 0);
    } else {
      oval(px, py, 2, 3, pupil);
      box(px - 1, py - 2, 2, 2, white);
      box(px, py + 2, 2, 1, navy);
    }
  }
  const beak = { "#": plum, y: gold, o: orange, s: sun, p: red };
  stamp(faceX - 3, faceY + 2, beak, grin ?
    ["..###..", ".#yyy#.", "#ssyyy#", ".#####.", ".#ppp#.", "..###.."] :
    ["..###..", ".#yyy#.", "#ssyyy#", ".#ooo#.", "..###.."]);
  for (let j = hy + 1; j <= hy + 13; j++) {
    for (let i = hx - 15; i <= hx + 15; i++) {
      if (((i - hx) / 14.44) ** 2 + ((j - hy) / 11.44) ** 2 > 1)
        pixels[j][i] = mask[j][i];
    }
  }
  if (portrait) return pixels;
  if (!work) {
    const envX = x + (done ? 7 : 4), envY = y + (done ? cycle([0,-2,-4,-4,-2,0]) : 1);
    stamp(envX - 6, envY, { "#": ink, w: white, s: shade, b: steel, r: red, c: crimson }, [
      ".###########.", "#wwwwwwwwwww#", "#wbwwwwwwwbw#", "#wwbbwwwbbww#",
      "#wwwwrwrwwww#", "#wwwbrrrbwww#", "#wbbwwcwwbbw#", "#sssssssssss#", ".###########."
    ]);
  } else {
    for (const sign of [-1,1]) {
      const k = x + sign * 10, h = y + 3 + sign * cycle([1,0,-1,-1,0,1]);
      oval(k, h, 4, 3, ink);
      oval(k, h, 3, 2, sky);
    }
    box(x - 11, base - 9, 23, 12, ink);
    box(x - 10, base - 8, 21, 9, steel);
    box(x - 10, base - 7, 21, 8, coal);
    box(x - 13, base + 1, 27, 2, ink);
    box(x - 12, base + 1, 25, 1, shade);
    for (let i = 0; i < 3; i++)
      box(x - 5 + i * 4, base - (col % 3 === i ? 5 : 4), 2, 2, col % 3 === i ? mint : ice);
  }
  function sparkle(a, b, r) {
    oval(a, b, r - 1, r - 1, orange);
    box(a - r, b, 2 * r + 1, 1, gold);
    box(a, b - r, 1, 2 * r + 1, gold);
    dot(a, b, white);
  }
  if (wave || done) {
    sparkle(5, 17, cycle([1,2,3,2]));
    sparkle(41, 10, cycle([3,2,1,2]));
  }
  if (ask) stamp(38, 4 + bob, { "#": ink, y: gold, w: sun }, [
    "..#####..", ".#wwyyy#.", "#wy###yy#", "#yy#.#yy#", ".##.#yy#.", "...#yy#..",
    "...#yy#..", "....##...", "...####..", "...#yy#..", "....##..."
  ]);
  if (error) {
    stamp(38, 4 + cycle([2,1,0,0,1,2,3,2]), { "#": plum, r: red, w: rose }, [
      ".####.", "#wrrr#", "#wrrr#", "#rrrr#", "#rrrr#", ".#rr#.", ".#rr#.", "..##..",
      ".####.", ".#rr#.", "..##.."
    ]);
    stamp(4, 14 + col, { "#": ink, s: sky, w: white }, [
      "..#..", ".#s#.", ".#s#.", "#wss#", "#wss#", ".###."
    ]);
  }
  if (row === 2) pixels.forEach(p => p.reverse());
  return pixels;
}

function uint32(n) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32BE(n);
  return bytes;
}

function png(w, h, sample) {
  const data = Buffer.alloc((w * 4 + 1) * h);
  for (let y = 0; y < h; y++) {
    for (let x = 0; x < w; x++) {
      const pixel = sample(x, y);
      if (pixel) data.writeUInt32BE(parseInt(pixel.padEnd(8, "f"), 16), 1 + y * (4 * w + 1) + x * 4);
    }
  }
  function chunk(name, bytes) {
    const payload = Buffer.concat([Buffer.from(name), bytes]);
    return Buffer.concat([uint32(bytes.length), payload, uint32(crc32(payload))]);
  }
  return Buffer.concat([
    Buffer.from("89504e470d0a1a0a", "hex"),
    chunk("IHDR", Buffer.concat([uint32(w), uint32(h), Buffer.from([8, 6, 0, 0, 0])])),
    chunk("IDAT", deflateSync(data, { level: 9 })),
    chunk("IEND", Buffer.alloc(0))
  ]);
}

const cells = [6,8,8,4,5,8,6,6,6,8,8].map((n, i) =>
  Array.from({ length: n }, (_, j) => frame(i, j)));
function sheet(scale) {
  return png(48 * 8 * scale, 52 * 11 * scale, (x, y) => {
    const u = Math.floor(x / scale), v = Math.floor(y / scale);
    return cells[Math.floor(v / 52)][Math.floor(u / 48)]?.[v % 52][u % 48];
  });
}

function icon(size) {
  if (size <= 24) {
    const mini = canvas(16, 16);
    mini.stamp(0,0,{"#":ink,b:blue,s:sky,l:light,n:navy,w:white,k:pupil,y:gold,r:rose,o:orange},[
      ".....###........",
      "......#s#.##....",
      "....###ss#b#....",
      "...#slssssbb#...",
      "..#slsssssbbb#..",
      ".#bsssssssssbb#.",
      ".#bswwwsswwwbb#.",
      "#bbwwwwwwwwwwbb#",
      "#bwwkkwwwwkkwwb#",
      "#bwwkkwwwwkkwwb#",
      "#nwrww#yy#wwrwn#",
      ".#wwwwwowwwwww#.",
      "..#wwwwwwwwww#..",
      "...#nwwwwwwn#...",
      "....########....",
      "................"
    ]);
    return png(size,size,(x,y) => mini.pixels[Math.floor(16*y/size)][Math.floor(16*x/size)]);
  }
  const face = frame(0,0,true);
  return png(size, size, (x, y) => {
    const u = Math.floor((x + .5) * 34 / size) + 7, v = Math.floor((y + .5) * 34 / size) + 6;
    return face[v][u];
  });
}

function ico(sizes) {
  const entries = [], images = [];
  let offset = 6 + 16 * sizes.length;
  for (const size of sizes) {
    const image = icon(size);
    const entry = Buffer.from([size & 255, size & 255, 0, 0, 1, 0, 32, 0, 0, 0, 0, 0, 0, 0, 0, 0]);
    entry.writeUInt32LE(image.length, 8);
    entry.writeUInt32LE(offset, 12);
    entries.push(entry);
    images.push(image);
    offset += image.length;
  }
  return Buffer.concat([Buffer.from([0,0,1,0,sizes.length,0]), ...entries, ...images]);
}

function icns() {
  const sizes = { icp4:16, icp5:32, icp6:64, ic07:128, ic08:256, ic09:512, ic10:1024, ic11:32, ic12:64, ic13:256, ic14:512 };
  const body = Buffer.concat(Object.entries(sizes).map(([key, size]) => {
    const image = icon(size);
    return Buffer.concat([Buffer.from(key), uint32(image.length + 8), image]);
  }));
  return Buffer.concat([Buffer.from("icns"), uint32(body.length + 8), body]);
}

function write(path, data) {
  writeFileSync(new URL("../" + path, import.meta.url), data);
}

write("assets/pets/pip/spritesheet.png", sheet(4));
write("native/res/app.ico", ico([16,20,24,32,40,48,64,128,256]));
write("native/res/app.icns", icns());
