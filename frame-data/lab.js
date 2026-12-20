function interactionLab(data, root) {
    const $ = selector => root.querySelector(selector);
    const end = array => array[array.length - 1];
    const name = id => data.fighters.find(f => f.id === id).name;
    const moves = fighter => fighter.groups.flatMap(group => group.moves);
    const slug = label => label.toLowerCase().replace(/[^a-z0-9]+/g, '-');
    const signed = frames => (frames > 0 ? '+' : frames < 0 ? '−' : '') + Math.abs(frames);
    const meters = cm => (cm / 100).toFixed(2) + ' m';
    const describe = e => e.result + ' · F' + e.at;
    const command = move => move.input.map(keys => keys.join(' + ')).join(' → ') || 'No input';
    const delta = run => run.ready[1] - run.ready[0];
    const margin = run => {
        const result = end(run.events).result;
        if (result === 'KO') return 'KO';
        if (result === 'Miss') return 'Miss';
        return signed(delta(run)) + ' F';
    };
    function node(tag, text, cls) {
        const item = document.createElement(tag);
        if (text != null) item.textContent = text;
        if (cls) item.className = cls;
        return item;
    }
    function link(label, hash, selected) {
        const a = node('a', label);
        a.href = hash;
        if (selected) a.setAttribute('aria-current', 'true');
        return a;
    }
    function path(fighter, move, exchange, run, reply) {
        const parts = [fighter.slug + '-lab', move.slug];
        if (exchange) parts.push(exchange.cm);
        if (run) parts.push(slug(run.response));
        if (reply) parts.push(slug(reply.name));
        return '#' + parts.join('/');
    }
    function defaultResponse(move, exchange) {
        const choice = {'breakfall':'Brace','ground-roll':'Roll','pin-escape':'Quick escape','low-kick':'Low guard'};
        const wanted = choice[move.slug] || (move.exchanges.length > 1 ? 'Guard' : '');
        return exchange.runs.find(r => r.response === wanted) || exchange.runs[0];
    }
    root.innerHTML = `
        <div class="lab-title">
            <div><h2>Interaction lab</h2><p id="roles"></p></div>
            <button id="compare-toggle" aria-expanded="false" aria-controls="compare">Compare builds</button>
        </div>
        <section id="compare" hidden>
            <div class="lab-line">
                <button id="save-build">Save current snapshot</button>
                <button id="open-build">Load earlier build</button>
                <input type="file" id="snapshot" accept=".json,.js" hidden>
            </div>
            <p id="compare-message" role="status">Choose a saved snapshot or an earlier data.js. Files stay on this device.</p>
            <div id="differences"></div>
        </section>
        <div class="lab-grid">
            <section class="lab-move">
                <div class="lab-line">
                    <label>Move<select id="attack"></select></label>
                    <label>Distance<select id="distance"></select></label>
                </div>
                <figure><img id="reference" alt=""><figcaption>Move reference</figcaption></figure>
                <div class="lab-line"><span id="command"></span><a id="card-back">Move card ↗</a></div>
                <div id="sample-stats"></div>
            </section>
            <section class="lab-flow">
                <div class="outcome" aria-live="polite">
                    <strong id="margin"></strong>
                    <p id="result"></p>
                    <p id="initiative"></p>
                </div>
                <h3 id="response-title"></h3>
                <div class="branch-table">
                    <div class="columns"><span>Response</span><span>Result</span><span>Frame</span><span>P1 adv.</span></div>
                    <div class="branches" id="responses"></div>
                </div>
                <div id="follow">
                    <div class="lab-line"><h3 id="reply-title"></h3><span class="lab-muted">P1 guards on reply</span></div>
                    <div id="replies"></div>
                </div>
            </section>
        </div>
        <section class="timeline">
            <div class="lab-line">
                <h3>Frame timeline</h3><span class="lab-muted">60 fps · Includes hitstop</span>
                <div class="transport">
                    <button id="prev-frame" aria-label="Previous frame">−1</button>
                    <button id="play-trace">Play</button>
                    <button id="next-frame" aria-label="Next frame">+1</button>
                    <output id="counter" for="scrub"></output>
                </div>
            </div>
            <div id="lanes"></div>
            <input type="range" min="1" id="scrub" aria-label="Inspect input frame">
            <div id="key"></div>
            <div id="moments"></div>
            <p id="readout"></p>
            <details><summary>How to read this exchange</summary>
                <p>F1 is the first input, including the setup for a string, clinch or ground action. The move card may count from the finishing move. Inputs below each lane show exactly what was held that frame. Active marks the whole attack window, even after contact.</p>
                <p>Advantage is P2’s first free input frame minus P1’s after the final event. A positive number favors P1. After a miss, the guide shows the remaining recovery instead of a hit or block advantage. A free frame doesn’t guarantee enough reach for a punish.</p>
                <p>Each reply restarts from the same exchange on P2’s first available frame after the event. P2 replaces the previous input with a single tap and P1 holds standing guard. The original advantage stays visible. The reference image identifies the move and does not follow the timeline.</p>
            </details>
        </section>`;

    let current, timer, lanes, events, frame, total;
    const colors = {
        'Startup':'#ffb962', 'Active':'#97df91', 'Recovery':'#99acdf', 'Hitstop':'#fff3d9',
        'Stun':'#ec8f71', 'Blockstun':'#e2a8b5', 'Ready':'#bdb8ad', 'Defense':'#8cbcc6',
        'Grapple':'#c3abdf', 'Ground':'#c9a588', 'Finished':'#d78882'
    };
    function category(state) {
        if (colors[state]) return state;
        if (['Holding','Held','Pinning','Pinned','Break'].includes(state)) return 'Grapple';
        if (['Grounded','Rolling','Falling'].includes(state)) return 'Ground';
        return 'Defense';
    }
    function pause() {
        cancelAnimationFrame(timer);
        timer = null;
        $('#play-trace').textContent = 'Play';
    }
    function seek(value) {
        frame = Math.max(1, Math.min(total, value));
        $('#scrub').value = frame;
        $('#counter').textContent = 'F' + frame + ' / ' + total;
        $('#prev-frame').disabled = frame === 1;
        $('#next-frame').disabled = frame === total;
        root.style.setProperty('--cursor', ((frame - .5) / total * 100) + '%');
        lanes.forEach((lane, index) => {
            const [,state,move,keys] = lane.find(segment => segment[0] >= frame);
            const row = $('#lanes').children[index];
            row.querySelector('strong').textContent = [move, state].filter(Boolean).join(' · ');
            row.querySelector('.keys-down').textContent = keys.length ? 'Holding ' + keys.join(' + ') : 'No input';
        });
        const latest = events.filter(e => e.at <= frame);
        $('#readout').textContent = latest.length ? latest.filter(e => e.at === end(latest).at).map(e =>
            ['F' + e.at, 'P' + (e.by + 1) + ' ' + e.move, e.result, e.site, e.damage ? e.damage + ' damage' : ''].filter(Boolean).join(' · ')
        ).join('  /  ') : 'Before the first event';
        for (const button of $('#moments').children) button.setAttribute('aria-pressed', Number(button.value) === frame);
    }
    $('#scrub').oninput = e => { pause(); seek(Number(e.target.value)); };
    $('#prev-frame').onclick = () => { pause(); seek(frame - 1); };
    $('#next-frame').onclick = () => { pause(); seek(frame + 1); };
    $('#play-trace').onclick = () => {
        if (timer) return pause();
        if (frame === total) seek(1);
        const start = performance.now(), from = frame;
        $('#play-trace').textContent = 'Pause';
        function advance(now) {
            seek(from + Math.floor(Math.max(0, now - start) * data.ticksPerSecond / 1000));
            if (frame === total) pause();
            else timer = requestAnimationFrame(advance);
        }
        timer = requestAnimationFrame(advance);
    };
    function phases(lane) {
        const spans = [];
        for (const [to,state,action] of lane) {
            const last = end(spans);
            if (last && last[1] === state && last[2] === action) last[0] = to;
            else spans.push([to,state,action]);
        }
        return spans;
    }
    function timeline(move, run, reply) {
        pause();
        lanes = run.lanes;
        events = run.events;
        if (reply) {
            const cutoff = run.ready[1] - 1;
            lanes = lanes.map((lane, i) => {
                const prefix = lane.filter(segment => segment[0] < cutoff);
                const tail = lane.find(segment => segment[0] >= cutoff);
                return [...prefix, [cutoff, ...tail.slice(1)], ...reply.lanes[i]];
            });
            events = events.concat(reply.events);
        }
        total = end(lanes[0])[0];
        $('#scrub').max = total;
        const used = new Set();
        $('#lanes').replaceChildren(...lanes.map((lane, i) => {
            const row = node('div', null, 'lane');
            const heading = node('div',null,'lane-title');
            heading.append(node('b', 'P' + (i+1) + ' · ' + name(i ? 3-move.p1 : move.p1)),node('strong'));
            const track = node('div',null,'track');
            track.style.setProperty('--frames',total);
            track.classList.toggle('dense',total > 100);
            let from = 1;
            for (const [to,state,action] of phases(lane)) {
                const color = category(state);
                used.add(color);
                const bar = node('div');
                bar.style.flex = to - from + 1;
                bar.append(node('span',state));
                bar.style.backgroundColor = colors[color];
                bar.title = [action,state,'F' + from + '–' + to].filter(Boolean).join(' · ');
                track.append(bar);
                from = to + 1;
            }
            track.onclick = e => {
                pause();
                const box = track.getBoundingClientRect();
                seek(1 + Math.floor(total * (e.clientX - box.left) / box.width));
            };
            row.append(heading,track,node('div',null,'keys-down'));
            return row;
        }));
        $('#key').replaceChildren(...Object.keys(colors).filter(k => used.has(k)).map(k => {
            const badge = node('span',k);
            badge.style.setProperty('--swatch',colors[k]);
            return badge;
        }));
        $('#moments').replaceChildren(...events.map(e => {
            const button = node('button','F' + e.at + ' · ' + e.result);
            button.value = e.at;
            button.onclick = () => { pause(); seek(e.at); };
            return button;
        }));
        seek(end(events).at);
    }

    function show(fighter, parts) {
        const move = moves(fighter).find(m => m.slug === parts[1]) || moves(fighter)[0];
        const exchange = move.exchanges.find(e => e.cm === Number(parts[2])) || move.exchanges[0];
        const run = exchange.runs.find(r => slug(r.response) === parts[3]) || defaultResponse(move,exchange);
        const reply = run.replies.find(r => slug(r.name) === parts[4]);
        const event = end(run.events);
        const first = !current;
        const changed = current && current.move !== move;
        current = {move,exchange,run,reply};
        root.hidden = false;
        document.title = move.name + ' · ' + fighter.name + ' · Interaction lab · Combate';
        $('#attack').replaceChildren(...fighter.groups.map(group => {
            const choices = node('optgroup');
            choices.label = group.title;
            for (const m of group.moves) choices.append(new Option(m.name,m.slug,false,m === move));
            return choices;
        }));
        $('#attack').onchange = e => {
            const other = moves(fighter).find(m => m.slug === e.target.value);
            const gap = other.exchanges.find(x => x.cm === exchange.cm) || other.exchanges[0];
            location.hash = path(fighter,other,gap,gap.runs.find(r => r.response === run.response));
        };
        $('#distance').replaceChildren(...exchangeOptions(move,exchange));
        $('#distance').disabled = move.exchanges.length === 1;
        $('#distance').onchange = e => {
            const gap = move.exchanges.find(x => x.cm === Number(e.target.value));
            location.hash = path(fighter,move,gap,run);
        };
        $('#reference').src = move.image;
        $('#reference').alt = fighter.name + ' · ' + move.name;
        $('#card-back').href = '#' + fighter.slug + '-move-' + move.slug;
        $('#command').textContent = 'Input · ' + command(move);
        $('#sample-stats').replaceChildren(...move.timings.slice(0,3).map(item => {
            const stat = node('div');
            stat.append(node('span',item.label),node('b',item.value.replace(/(\d)-(?=\d)/g,'$1–')));
            return stat;
        }));
        const p1 = name(move.p1), p2 = name(3-move.p1);
        const outcome = $('.outcome');
        if (exchange.runs.length > 4) {
            if (outcome.parentNode !== $('.lab-move')) $('.lab-move').append(outcome);
        } else if (outcome.parentNode !== $('.lab-flow')) $('.lab-flow').prepend(outcome);
        $('#roles').textContent = 'P1 ' + p1 + '  /  P2 ' + p2;
        $('#response-title').textContent = move.p1 === fighter.id ? 'Choose a response for P2' : 'Defend against the foot sweep as P2';
        const focus = document.activeElement?.closest('#responses, #replies');
        $('#responses').replaceChildren(...exchange.runs.map(r => {
            const a = link(null,path(fighter,move,exchange,r),r === run);
            const last = end(r.events);
            const score = last.result === 'Miss' || last.result === 'KO' ? '—' : margin(r);
            const result = (last.by ? 'P2 ' : '') + last.result;
            a.setAttribute('aria-label', r.response + ', ' + result + ' on frame ' + last.at +
                (score === '—' ? '' : ', P1 advantage ' + delta(r) + ' frames'));
            a.append(node('b',r.response),node('span',result),
                node('span',last.at),node('b',score,score === '—' || !delta(r) ? '' : delta(r)<0 ? 'negative' : 'positive'));
            return a;
        }));
        const [a,b] = run.ready;
        const leadFrames = Math.abs(delta(run));
        const lead = (a < b ? p1 : p2) + ' acts ' + leadFrames + (leadFrames === 1 ? ' frame' : ' frames') + ' earlier';
        const miss = event.result === 'Miss';
        const recovery = Math.max(0,run.ready[event.by] - event.at - 1);
        $('#margin').textContent = !a ? 'Knockout' : miss ? 'Miss · ' + recovery + ' recovery frames'
            : a === b ? 'Both fighters can act together' : lead;
        const site = (event.site || '').replace(/^L /, 'Left ').replace(/^R /, 'Right ');
        $('#result').textContent = [(event.by ? 'P2 ' : '') + event.move, event.result + ' on frame ' + event.at, site].filter(Boolean).join(' · ');
        $('#initiative').textContent = !a ? 'The round ends here.' : 'P1 ready on frame ' + a + ' · P2 ready on frame ' + b;
        $('#follow').hidden = !run.replies.length;
        $('#reply-title').textContent = 'P2 reply on frame ' + b;
        $('#replies').replaceChildren(link('No reply',path(fighter,move,exchange,run),!reply),...run.replies.map(r => {
            const a = link(r.name,path(fighter,move,exchange,run,r),r === reply);
            a.append(node('span',describe(end(r.events))));
            return a;
        }));
        if (focus) focus.querySelector('[aria-current]')?.focus({preventScroll:true});
        timeline(move,run,reply);
        if (first || changed) window.scrollTo(0,0);
    }
    function exchangeOptions(move, selected) {
        return [...move.exchanges].sort((a,b) => a.cm - b.cm).map(gap =>
            new Option(meters(gap.cm),gap.cm,false,gap === selected));
    }
    function switchFighter(fighter) {
        if (!current) return '#' + fighter.slug + '-lab/body-kick/140/guard';
        const {move,exchange,run,reply} = current;
        const match = moves(fighter).find(m => m.slug === move.slug);
        return match ? path(fighter,match,exchange,run,reply) : '#' + fighter.slug + '-lab/clinch';
    }
    function close() {
        pause();
        current = null;
        root.hidden = true;
    }

    $('#differences').onclick = e => {
        if (e.target.closest('a')) $('#compare-toggle').click();
    };
    function compare(previous, fileName) {
        if (previous.ticksPerSecond !== data.ticksPerSecond || !previous.fighters?.length)
            throw new Error('Expected a frame guide snapshot at the same tick rate.');
        const changes = [];
        let matches = 0, cases = 0;
        function change(fighter, move, what, before, now, url) {
            const row = link(null,url);
            row.append(node('b',fighter.name + ' · ' + move.name),node('span',what),node('span',before + ' → ' + now));
            changes.push(row);
        }
        for (const fighter of data.fighters) {
            const past = previous.fighters.find(f => f.slug === fighter.slug);
            if (!past) continue;
            const pastMoves = moves(past), currentMoves = moves(fighter);
            for (const old of pastMoves) {
                if (!currentMoves.some(m => m.slug === old.slug))
                    change(fighter,old,'Move','Available','Removed','#' + fighter.slug);
            }
            for (const move of currentMoves) {
                const old = pastMoves.find(m => m.slug === move.slug);
                const cardUrl = '#' + fighter.slug + '-move-' + move.slug;
                if (!old) {
                    change(fighter,move,'Move','Unavailable','Added',cardUrl);
                    continue;
                }
                matches++;
                if (command(old) !== command(move)) change(fighter,move,'Input',command(old),command(move),cardUrl);
                for (const item of [...move.timings,...move.details]) {
                    const prior = [...old.timings,...old.details].find(t => t.label === item.label);
                    const value = t => [t.value,t.sub].filter(Boolean).join(' · ');
                    if (prior && value(prior) !== value(item))
                        change(fighter,move,item.label,value(prior),value(item),cardUrl);
                }
                if (!old.exchanges) continue;
                if (old.p1 !== move.p1) {
                    change(fighter,move,'P1 changed',old.p1,move.p1,cardUrl);
                    continue;
                }
                for (const pastGap of old.exchanges) {
                    const gap = move.exchanges.find(x => x.cm === pastGap.cm);
                    for (const r of pastGap.runs) if (!gap?.runs.some(item => item.response === r.response))
                        change(fighter,move,meters(pastGap.cm) + ' · ' + r.response,'Measured','Removed',cardUrl);
                }
                for (const gap of move.exchanges) {
                    const baseline = old.exchanges.find(x => x.cm === gap.cm);
                    for (const run of gap.runs) {
                        const origin = baseline?.runs.find(r => r.response === run.response);
                        const prefix = meters(gap.cm) + ' · ' + run.response;
                        if (!origin) {
                            change(fighter,move,prefix,'Unavailable','Measured',path(fighter,move,gap,run));
                            continue;
                        }
                        cases++;
                        const results = trace => trace.events.map(e => 'P' + (e.by + 1) + ' ' + e.move + ' ' + describe(e) +
                            (e.site ? ' · ' + e.site : '') + (e.damage ? ' · ' + e.damage + ' dmg' : '')).join(' / ');
                        const ready = trace => trace.ready.map(f => f ? 'F' + f : '—').join(' / ');
                        function compareTrace(label, oldTrace, trace, reply) {
                            const url = path(fighter,move,gap,run,reply);
                            if (!trace || !oldTrace || results(oldTrace) !== results(trace))
                                change(fighter,move,label,oldTrace ? results(oldTrace) : 'Unavailable',trace ? results(trace) : 'Unavailable',url);
                            else if (JSON.stringify(oldTrace.lanes) !== JSON.stringify(trace.lanes)) {
                                const state = (lane, tick) => {
                                    const segment = lane.find(s => s[0] >= tick);
                                    return segment ? [segment[1],segment[2],segment[3].join('+')].filter(Boolean).join(' · ') : 'End';
                                };
                                for (let tick=1; tick<=end(trace.lanes[0])[0]+1; tick++) {
                                    const p = trace.lanes.findIndex((lane,j) => state(oldTrace.lanes[j],tick) !== state(lane,tick));
                                    if (p < 0) continue;
                                    change(fighter,move,label + ' · P' + (p+1) + ' F' + tick,
                                        state(oldTrace.lanes[p],tick),state(trace.lanes[p],tick),url);
                                    break;
                                }
                            }
                        }
                        compareTrace(prefix,origin,run);
                        if (ready(origin) !== ready(run)) change(fighter,move,prefix + ' · Ready P1 / P2',ready(origin),ready(run),path(fighter,move,gap,run));
                        for (const label of new Set([...run.replies,...origin.replies].map(r => r.name))) {
                            const reply = run.replies.find(r => r.name === label);
                            compareTrace(prefix + ' · ' + label,origin.replies.find(r => r.name === label),reply,reply);
                        }
                    }
                }
            }
        }
        if (!matches) throw new Error('No matching fighters and moves.');
        $('#compare-message').textContent = fileName + ' → current · ' + matches + ' matching moves · ' +
            (cases ? cases + ' matching exchanges' : 'card values only') + ' · ' + changes.length + ' changes';
        $('#differences').replaceChildren(...changes);
    }

    const history = document.getElementById('private-history');
    if (history) $('#compare').append(history.content.cloneNode(true));
    $('#compare-toggle').onclick = () => {
        $('#compare').hidden = !$('#compare').hidden;
        $('#compare-toggle').setAttribute('aria-expanded', !$('#compare').hidden);
    };
    $('#save-build').onclick = () => {
        const file = new Blob([JSON.stringify(data)],{type:'application/json'});
        const save = node('a');
        save.href = URL.createObjectURL(file);
        save.download = 'combate-' + new Date().toISOString().slice(0,19).replaceAll(':','-') + '.json';
        save.click();
        setTimeout(() => URL.revokeObjectURL(save.href),1000);
    };
    $('#open-build').onclick = () => $('#snapshot').click();
    $('#snapshot').onchange = async e => {
        const file = e.target.files[0];
        if (!file) return;
        e.target.value = '';
        $('#differences').replaceChildren();
        try {
            if (file.size > 16 * 1024 * 1024) throw new Error();
            const json = (await file.text()).trim().replace(/^window\.FRAME_DATA\s*=\s*/, '').replace(/;$/, '');
            compare(JSON.parse(json),file.name);
        } catch {
            $('#compare-message').textContent = 'Cannot compare this file. Choose a matching Combate snapshot or data.js under 16 MB.';
        }
    };
    return {show,close,switchFighter};
}
