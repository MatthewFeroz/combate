import { homedir } from 'node:os';
import { copyFile, mkdir, mkdtemp, readFile, writeFile } from 'node:fs/promises';
import { join, resolve } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const root = fileURLToPath(new URL('../', import.meta.url));
const guide = join(root,'frame-data');
const client = join(homedir(),'Library','Application Support','CombateLab','client','agent','database.mjs');

async function history() {
    const { planetScale, readProfile } = await import(pathToFileURL(client));
    const db = planetScale(readProfile());
    try {
        await db.connect();
        await db.query('BEGIN ISOLATION LEVEL REPEATABLE READ READ ONLY');
        await db.query("SET LOCAL statement_timeout = '6s'");
        const { rows } = await db.query(`
            WITH builds AS (
                SELECT source_sha256, platform,
                    row_number() OVER (PARTITION BY platform ORDER BY max(recorded_at) DESC, source_sha256) AS rank
                FROM agent_lab.fight_tests GROUP BY source_sha256, platform
            ), trials AS (
                SELECT DISTINCT ON (platform, source_sha256, input_sha256)
                    platform, source_sha256, input_sha256, rank, case_id, events, errors, metrics
                FROM agent_lab.fight_tests JOIN builds USING (platform, source_sha256)
                WHERE rank <= 2
                ORDER BY platform, source_sha256, input_sha256, recorded_at DESC, uploaded_at DESC, state_sha256
            )
            SELECT current_run.platform, current_run.case_id,
                   left(previous.source_sha256, 8) AS earlier, left(current_run.source_sha256, 8) AS latest,
                   previous.events AS before_events, current_run.events AS events,
                   previous.errors AS before_errors, current_run.errors AS errors,
                   previous.metrics AS before_metrics, current_run.metrics AS metrics
            FROM trials current_run JOIN trials previous USING (platform, input_sha256)
            WHERE current_run.rank = 1 AND previous.rank = 2
            ORDER BY current_run.platform, current_run.case_id`);
        await db.query('ROLLBACK');
        return rows;
    } finally {
        await db.end();
    }
}

function report(rows) {
    const escape = value => String(value).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;');
    const pairs = new Set(), outcomes = [], metrics = [];
    for (const row of rows) {
        pairs.add(row.platform + ' · ' + row.earlier + ' → ' + row.latest);
        const differences = [];
        function diff(label,before,after) {
            if (before !== after) differences.push(escape(label + ' · ' + (before ?? '—') + ' → ' + (after ?? '—')));
        }
        diff('Events',row.before_events || 'None',row.events || 'None');
        diff('Expectations',row.before_errors || 'Pass',row.errors || 'Pass');
        const changes = differences.length ? outcomes : metrics;
        for (const field of Object.keys(row.metrics).sort()) {
            if (Object.hasOwn(row.before_metrics,field)) diff(field.replaceAll('_',' '),row.before_metrics[field],row.metrics[field]);
        }
        if (differences.length) changes.push('<details><summary>' + escape(row.platform + ' · ' + row.case_id) +
            '</summary>' + differences.join('<br>') + '</details>');
    }
    return '<details><summary>Private PlanetScale history · ' + rows.length + ' matched tests · ' + (outcomes.length + metrics.length) +
        ' changed</summary><p>Latest two recorded builds per platform with identical test inputs. These runs are independent of the guide snapshots.</p><p>' +
        [...pairs].map(escape).join('<br>') + '</p><p>' + outcomes.length +
        ' with event or expectation changes · ' + metrics.length + ' with measurement changes only</p>' +
        outcomes.join('') + metrics.join('') + '</details>';
}

async function main() {
    const rows = await history();
    const html = await readFile(join(guide,'index.html'),'utf8');
    if (!html.includes('<main id="lab"')) throw new Error('Missing interaction lab');
    const data = JSON.parse((await readFile(join(guide,'data.js'),'utf8')).trim().replace(/^window\.FRAME_DATA=/,'').replace(/;$/,''));
    const output = resolve(root,'dist');
    await mkdir(output,{recursive:true});
    const dir = await mkdtemp(join(output,'Combate-Lab-'));
    await mkdir(join(dir,'moves'));
    for (const file of ['lab.css','lab.js','data.js','Jost.ttf','Jost-OFL.txt']) await copyFile(join(guide,file),join(dir,file));
    for (const fighter of data.fighters) for (const group of fighter.groups) for (const move of group.moves) {
        for (const media of [move.image, move.clip].filter(Boolean)) {
            if (!/^moves\/[12]-[a-z0-9-]+\.(webp|mp4)$/.test(media)) throw new Error('Unexpected guide asset');
            await copyFile(join(guide,media),join(dir,media));
        }
    }
    const extra = '<template id="private-history">' + report(rows) + '</template>';
    const page = html.replace('<main id="lab"',() => extra + '\n<main id="lab"')
        .replace('<script src="lab.js">','<script>if (!location.hash) location.hash="grappler-lab/body-kick/140/guard";</script>\n<script src="lab.js">');
    const file = join(dir,'index.html');
    await writeFile(file,page,{mode:0o600});
    console.log('Private lab snapshot · ' + rows.length + ' paired tests\n' + file);
}

main().catch(error => {
    console.error('Cannot export private history. Check the local CombateLab client and frame guide.',error.code || '');
    process.exitCode = 1;
});
