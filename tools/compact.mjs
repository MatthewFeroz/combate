import { readFileSync, writeFileSync } from 'node:fs';
import { MeshoptEncoder, MeshoptSimplifier } from '../.build/packing/node_modules/meshoptimizer/index.js';

await Promise.all([MeshoptEncoder.ready, MeshoptSimplifier.ready]);
const stride = 48;
for (const name of ['kai', 'rook']) {
  const file = readFileSync(`assets/${name}.mesh`);
  const count = file.readUInt32LE(0);
  const header = file.length - count * stride - file.readUInt32LE(4) * 4;
  const vertices = new Float32Array(file.buffer, file.byteOffset + header, count * stride / 4);
  const triangles = new Uint32Array(file.buffer, file.byteOffset + header + count * stride);
  const groups = [[], [], [], [], []];
  for (let index = 0; index < triangles.length; index += 3) {
    const material = file[header + triangles[index] * stride + 27];
    groups[material].push(triangles[index], triangles[index+1], triangles[index+2]);
  }
  const limits = [14800, 3970, 1890, 1950, 6900];
  const normals = new Float32Array(count * 3);
  for (let index = 0; index < count; index++) {
    normals.set(vertices.subarray(index * 12 + 3, index * 12 + 6), index * 3);
  }
  const reduced = groups.flatMap((group, material) => {
    const [result] = MeshoptSimplifier.simplifyWithAttributes(
      new Uint32Array(group), vertices, stride / 4, normals, 3, [.015, .015, .015], null,
      limits[material] * 3, .025, ['Sparse', 'RegularizeLight', 'Permissive']);
    return Array.from(result);
  });
  const indices = new Uint32Array(reduced);
  const [remap, used] = MeshoptEncoder.reorderMesh(indices, true, true);
  const result = Buffer.alloc(header + used * stride);
  file.copy(result, 0, 0, header);
  result.writeUInt32LE(used, 0);
  result.writeUInt32LE(indices.length, 4);
  for (let index = 0; index < remap.length; index++) {
    if (remap[index] < 0 || remap[index] >= used) continue;
    const offset = header + index * stride;
    file.copy(result, header + remap[index] * stride, offset, offset + stride);
  }
  console.log(`${name}: ${used} vertices, ${indices.length / 3} triangles`);
  writeFileSync(`.build/packing/${name}.mesh`, Buffer.concat([result, Buffer.from(indices.buffer)]));
}
