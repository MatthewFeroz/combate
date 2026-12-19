import { homedir } from "node:os";
import { join } from "node:path";
import { pathToFileURL } from "node:url";

const client = join(homedir(), "Library", "Application Support", "CombateLab", "client", "agent", "database.mjs");
let db;
try {
  const { planetScale, readProfile } = await import(pathToFileURL(client));
  db = planetScale(readProfile());
  await db.connect();
  await db.query("BEGIN ISOLATION LEVEL REPEATABLE READ READ ONLY");
  await db.query("SET LOCAL statement_timeout = '6s'");
  const totals = await db.query(`
    SELECT count(*)::int AS results, count(DISTINCT input_sha256)::int AS inputs,
           count(DISTINCT source_sha256)::int AS builds, max(recorded_at) AS latest
    FROM agent_lab.fight_tests`);
  const failures = await db.query(`
    WITH ranked AS (
      SELECT case_id, platform, recorded_at, errors, inputs::text AS spec,
             row_number() OVER (PARTITION BY input_sha256, platform ORDER BY recorded_at DESC, uploaded_at DESC, state_sha256) AS rank
      FROM agent_lab.fight_tests
    ), last_failure AS (
      SELECT DISTINCT ON (case_id, platform) case_id, platform, recorded_at, errors, spec, rank > 1 AS recovered
      FROM ranked WHERE errors <> '' AND (rank = 1 OR $1)
      ORDER BY case_id, platform, (rank = 1) DESC, recorded_at DESC
    )
    SELECT * FROM last_failure ORDER BY recovered, recorded_at DESC, case_id, platform LIMIT 101`, [process.argv[2] === "--include-fixed"]);
  await db.query("ROLLBACK");
  console.log(JSON.stringify({ ...totals.rows[0], failures: failures.rows }));
} catch (error) {
  console.error("Combate Lab read failed", /^[A-Z0-9_]{3,32}$/.test(error.code) ? error.code : "UNAVAILABLE");
  process.exitCode = 1;
} finally {
  await db?.end();
}
