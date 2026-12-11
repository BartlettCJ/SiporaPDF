import { fileURLToPath } from "node:url";

// Keep the inherited Bun entry point on the same offline pipeline as the viewer.
export async function main(args: string[] = []) {
  const script = new URL("../sipora/tools/build_manual.py", import.meta.url);
  const proc = Bun.spawn(["python", fileURLToPath(script), ...args], {
    stdout: "inherit",
    stderr: "inherit",
  });
  const code = await proc.exited;
  if (code !== 0) {
    throw new Error(`build_manual.py exited with code ${code}`);
  }
}

if (import.meta.main) {
  await main(process.argv.slice(2));
}
