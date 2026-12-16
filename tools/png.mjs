import { deflateSync, crc32 } from "node:zlib";

export function uint32(n) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32BE(n);
  return bytes;
}

export function png(w, h, sample) {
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
