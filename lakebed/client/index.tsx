import { useEffect, useRef, useState } from "preact/hooks";
import createFaultline from "./runtime";
import { credits, payload } from "./data";

function unpackMesh(data: Uint8Array) {
  const [count, size] = new Uint32Array(data.buffer, 0, 2);
  const header = data.byteLength - count * 31 - size * 2;
  const mesh = new Uint8Array(header + count * 48 + size * 4);
  mesh.set(data.subarray(0, header));
  const vertices = new Float32Array(mesh.buffer, header, count * 12);
  const indices = new Uint32Array(mesh.buffer, header + count * 48);
  const coords = new Int16Array(3);
  const normals = new Int8Array(data.buffer, header + count * 6, count * 3);
  for (let index = 0; index < count; index++) {
    const offset = header + index * 48;
    for (let axis = 0; axis < 3; axis++) {
      const base = header + index + count * 2 * axis;
      coords[axis] += data[base] | (data[base + count] << 8);
      vertices[index * 12 + axis] = coords[axis] / 2000;
      vertices[index * 12 + axis + 3] = normals[axis * count + index] / 127;
    }
    for (let field = 0; field < 22; field++) mesh[offset + 26 + field] = data[header + (9 + field) * count + index];
    mesh[offset + 24] = mesh[offset + 25] = mesh[offset + 26];
  }
  let previous = 0;
  for (let index = 0; index < size; index++) {
    const base = header + count * 31 + index;
    previous = (previous + data[base] + (data[base + size] << 8)) & 65535;
    indices[index] = previous;
  }
  return mesh;
}

async function unpack(encoded: string) {
  const decoded = atob(encoded);
  const binary = new Uint8Array(decoded.length);
  for (let index = 0; index < decoded.length; index++) binary[index] = decoded.charCodeAt(index);
  const stream = new Blob([binary]).stream().pipeThrough(new DecompressionStream("gzip"));
  return new Uint8Array(await new Response(stream).arrayBuffer());
}

type Runtime = { FS: { mkdir(path: string): void; writeFile(path: string, bytes: Uint8Array): void } };

async function start(canvas: HTMLCanvasElement, status: (message: string) => void) {
  const { game, ...files } = payload;
  const program = await WebAssembly.compile(await unpack(game));
  const assets = await Promise.all(Object.entries(files).map(async ([name, value]) => {
    const data = await unpack(value);
    return { name, bytes: name.endsWith(".mesh") ? unpackMesh(data) : data };
  }));
  const failed = () => status("Unable to start. Enable WebGL 2 and hardware acceleration, then reload.");
  canvas.addEventListener("webglcontextlost", () => status("Graphics context lost. Reload to restart."));
  await createFaultline({
    canvas,
    instantiateWasm(imports: WebAssembly.Imports, ready: (instance: WebAssembly.Instance) => void) {
      ready(new WebAssembly.Instance(program, imports));
    },
    preRun({ FS }: Runtime) {
      FS.mkdir("/assets");
      for (const { name, bytes } of assets) FS.writeFile(`/assets/${name}`, bytes);
    },
    onAbort: failed,
  });
  canvas.focus();
  status("");
}

export function App() {
  const canvas = useRef<HTMLCanvasElement>(null);
  const [message, status] = useState("Loading the fight lab…");
  useEffect(() => {
    start(canvas.current!, status).catch(error => {
      console.error(error);
      status("Could not start Fight Club. Use a current desktop browser with WebGL 2 enabled.");
    });
  }, []);
  return (
    <main style={{ position: "fixed", inset: 0, background: "#090e11", color: "#e8eeef" }}>
      <canvas id="canvas" ref={canvas} tabIndex={0} onContextMenu={event => event.preventDefault()}
        aria-label="Fight Club. Press H for controls. 1 training, 2 local versus, 3 versus CPU."
        style={{ display: "block", width: "100%", height: "100%", outline: "none", touchAction: "none" }} />
      {message && (
        <div role="status" style={{ position: "absolute", inset: 0, display: "grid", placeContent: "center", textAlign: "center", gap: 14, font: "15px system-ui" }}>
          <strong style={{ font: "italic 950 30px system-ui" }}><span style={{ color: "#ff824c" }}>//</span> FIGHT CLUB</strong>
          {message}
        </div>
      )}
      <pre hidden id="credits">{credits}</pre>
    </main>
  );
}
