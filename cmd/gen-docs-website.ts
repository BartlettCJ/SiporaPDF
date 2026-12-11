// Generate a local website from the same sources as the embedded manual.
import { main } from "./gen-docs.ts";

if (import.meta.main) {
  await main(process.argv.slice(2));
}
