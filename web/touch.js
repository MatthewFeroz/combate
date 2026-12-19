function createFightControls(commands) {
    const options = new URLSearchParams(location.search);
    if (options.get('touch') !== '1' && !matchMedia('(pointer: coarse)').matches) return null;

    const preventDefault = event => {
        if (event.cancelable) event.preventDefault();
    };
    const host = document.createElement('section');
    host.onmousedown = preventDefault;
    document.addEventListener('gesturestart', preventDefault, {passive: false});
    const root = host.attachShadow({mode: 'open'});
    const canvas = Module.canvas;
    canvas.style.pointerEvents = 'none';
    const portrait = matchMedia('(orientation: portrait)');
    root.innerHTML = `
    <style>
    :host{position:fixed;inset:0;z-index:2;display:block;color:#f5f8fa;font:600 14px system-ui,sans-serif;
        --fire:#ff824c;--ice:#91def7;--edge:max(14px,env(safe-area-inset-left),env(safe-area-inset-right));
        --bottom:max(14px,env(safe-area-inset-bottom));--key:clamp(46px,min(8.5vw,16dvh),72px);
        user-select:none;-webkit-user-select:none;-webkit-touch-callout:none;touch-action:none;-webkit-tap-highlight-color:transparent}
    *{box-sizing:border-box} [hidden]{display:none!important}
    button{font:inherit;color:inherit;background:#101a22d9;border:1px solid #ffffff42;border-radius:12px;
        min-height:44px;touch-action:none;cursor:pointer;letter-spacing:.015em;padding:0 10px}
    button:active,button.held{background:var(--fire);color:#160f0b;border-color:#ffd3bc}
    header{position:absolute;inset:0 0 auto;display:flex;gap:12px;align-items:center;
        padding:calc(8px + env(safe-area-inset-top)) var(--edge) 24px;background:linear-gradient(#05090eee,transparent)}
    .side{flex:1;min-width:0;font-size:11px;letter-spacing:.09em;color:var(--ice)}
    .side:last-of-type{text-align:right;color:var(--fire)}
    .life{display:block;margin-top:5px;background:#fff3;transform:skew(-14deg);overflow:hidden}
    .life i{display:block;background:currentColor;height:7px;transform-origin:left;transition:transform .13s}
    .side:last-of-type i{transform-origin:right}
    #clock{text-align:center;font-size:12px;font-variant-numeric:tabular-nums;letter-spacing:.06em}
    #clock b{font-size:20px;display:block;line-height:1.1}
    #pause{width:44px;display:grid;place-items:center;background:#0b1119ab}
    #pause:after{content:'';width:5px;height:14px;border-inline:4px solid currentColor}
    #perf{position:absolute;top:calc(55px + env(safe-area-inset-top));left:var(--edge);pointer-events:none;
        font:600 11px ui-monospace,monospace;background:#090e16bc;padding:3px 6px;border-radius:4px}
    #call{position:absolute;top:26%;width:100%;text-align:center;text-shadow:0 2px 12px #000;font:italic 950 clamp(22px,5vw,40px) system-ui}
    #hint{position:absolute;bottom:var(--bottom);left:50%;transform:translateX(-50%);text-align:center;
        font-size:13px;text-shadow:0 2px 4px #000;max-width:33vw}
    #left,#right{position:absolute;bottom:var(--bottom);display:grid;gap:8px}
    #left{left:var(--edge);justify-items:center}
    #right{right:var(--edge);grid-template-columns:repeat(3,var(--key))}
    [data-bit]{font-weight:750;font-size:clamp(11px,1.65vw,14px);padding:0 2px;border-radius:50%;
        height:var(--key);background:linear-gradient(150deg,#2e3945d9,#0c121bea);box-shadow:inset 0 1px 1px #fff2,0 4px 10px #0003}
    [data-bit='64'],[data-bit='128']{border-color:#ff9567bb;color:#ffb491}
    [data-bit='16'],[data-bit='32']{border-color:#91def799;color:var(--ice)}
    [data-bit='32']{height:44px;width:76%;border-radius:24px}
    #stick{position:relative;width:calc(var(--key) * 2.16);aspect-ratio:1;border:1px solid #ffffff47;
        border-radius:50%;background:radial-gradient(#07121bd9 22%,#13232ab0 65%,#bddbed3d);touch-action:none}
    #stick:before,#stick:after{content:'';position:absolute;inset:8% 49%;background:#ffffff45}
    #stick:after{transform:rotate(90deg)}
    #thumb{position:absolute;inset:27%;z-index:1;border:1px solid #c1ecff99;border-radius:50%;
        background:linear-gradient(150deg,#628194,#293742);box-shadow:0 3px 9px #0009}
    #menu{position:absolute;inset:0;display:grid;align-content:safe center;justify-items:center;
        background:linear-gradient(100deg,#050a10c9,#090d15a8);overflow:auto;touch-action:pan-y;
        padding:calc(10px + env(safe-area-inset-top)) var(--edge) var(--bottom)}
    article{width:min(100%,354px);text-align:center}
    h1{font:italic 1000 clamp(28px,6vmin,40px)/1 system-ui;letter-spacing:-.045em;margin:0}
    h1 em{color:var(--fire);margin-right:9px}p{margin:8px 0 18px;color:#dae3e9;font-size:13px}
    nav{display:grid;grid-template-columns:1fr 1fr;gap:8px}nav button{background:#111c26f2}
    .primary{grid-column:1/-1;background:var(--fire);border-color:transparent;color:#1d110b;font-weight:850;min-height:50px}
    #guide{font-size:13px;text-align:left;line-height:1.55;background:#0b131bed;border-radius:14px;padding:14px}
    #guide b{color:var(--fire)}#guide button{display:block;width:100%;margin-top:10px}
    #notice{display:block;margin-top:8px;font-size:12px;overflow-wrap:anywhere;user-select:text;-webkit-user-select:text}
    #rotate{display:none}
    @media(orientation:portrait){
        #menu,#play{display:none}
        #rotate{position:absolute;inset:0;display:grid;place-content:center;justify-items:center;text-align:center;
            padding:var(--edge);background:radial-gradient(ellipse at center,#1b2a34,#070b10 75%)}
        #rotate svg{margin:0 0 24px;color:var(--fire)}
        #rotate strong{font:italic 950 clamp(24px,7vw,34px)/1.1 system-ui;letter-spacing:-.035em}
        #rotate p{max-width:28ch;line-height:1.5;margin:12px 0 0}
    }
    @media(max-height:365px){p{margin:6px 0 10px}nav{gap:5px}h1{font-size:26px}#menu{padding-top:6px}}
    </style>
    <div id="rotate" role="status">
        <svg width="98" height="86" viewBox="0 0 98 86" fill="none" stroke="currentColor" stroke-width="4" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
            <path d="M21 26a31 31 0 0 1 56 0m-13-4 14 5 4-14"/>
            <rect x="6" y="37" width="86" height="44" rx="8" stroke="#f5f8fa"/><path d="M82 54v10"/>
        </svg>
        <strong>ROTATE YOUR PHONE</strong>
        <p>Combate plays in landscape. Turn off rotation lock if needed.</p>
    </div>
    <div id="play" hidden>
        <header>
            <div class="side"><span id="you"></span><span class="life"><i></i></span></div>
            <div id="clock"><b></b><small></small></div>
            <div class="side"><span id="rival"></span><span class="life"><i></i></span></div>
            <button id="pause" data-command="pause" aria-label="Pause"></button>
        </header>
        <small id="perf" hidden></small><div id="call"></div><div id="hint"></div>
        <div id="left"><button data-bit="32">Duck</button><div id="stick" aria-label="Move"><div id="thumb"></div></div></div>
        <div id="right">
            <button data-bit="1024">Grab</button><button data-bit="64">Jab</button><button data-bit="128">Cross</button>
            <button data-bit="16">Guard</button><button data-bit="256">Low</button><button data-bit="512">Kick</button>
        </div>
    </div>
    <div id="menu"><article>
        <div id="choices">
            <h1><em>//</em><span id="title">COMBATE</span></h1>
            <p id="subtitle">First to two rounds</p>
            <nav>
                <button class="primary" data-command="cpu">Fight CPU</button>
                <button id="mode" data-command="training">Training</button>
                <button id="help">Moves</button>
                <button id="restart" data-command="reset" hidden>Restart</button>
                <button id="swap" data-command="swap" hidden>Swap fighters</button>
                <button id="sound" data-command="mute">Mute</button>
                <button id="share">Share game</button>
            </nav>
            <output id="notice"></output>
        </div>
        <div id="guide" hidden>
            <b>Move</b> Drag the stick. Up and down sidestep or roll after a fall.<br>
            <b>Defend</b> Hold Guard. Add Duck to block low.<br>
            <b>Strike</b> Tap Jab, Cross, Low or Kick. Hold Duck for a body cross.<br>
            <b>Boxing</b> Move away + Jab for a hook. Try Jab, Jab, Cross or Jab, Cross, Jab. Hold Guard to cover gaps.<br>
            <b>Direction</b> Move toward your rival for a push kick, away for a knee with Low.<br>
            <b>Grab</b> Tap for a clinch, move in for a sweep or move away for sasae. In a clinch, tap Low to knee or Grab to trip.<br>
            <b>Ground</b> Hold Guard to brace. Tap Grab to pin or escape. Guard holds a pin. Up or down + Grab turns out.<br>
            <b>Fighter 01 · Clinch</b> Tap Jab to sweep or Cross for a shoulder throw.
            <button id="back">Back</button>
        </div>
    </article></div>`;
    document.body.append(host);
    const find = selector => root.querySelector(selector);
    const stick = find('#stick'), thumb = find('#thumb');
    const buttons = [...root.querySelectorAll('[data-bit]')];
    const grab = find('[data-bit="1024"]'), jab = find('[data-bit="64"]'), cross = find('[data-bit="128"]');
    const low = find('[data-bit="256"]'), kick = find('[data-bit="512"]');
    const pointers = new Map();
    let stickId = null, direction = 0, held = 0, pending = 0, command = 0;
    let started = false, facingRight = true, grappling = false;

    function refresh() {
        held = direction;
        for (const bit of pointers.values()) held |= bit;
        for (const button of buttons) button.classList.toggle('held', !!(held & +button.dataset.bit));
        const movement = grappling ? 0 : direction;
        const toward = movement & (facingRight ? 2 : 1), away = movement & (facingRight ? 1 : 2);
        grab.textContent = grappling ? 'Grab' : toward ? 'Sweep' : away ? 'Sasae' : 'Clinch';
        jab.textContent = away ? 'Hook' : 'Jab';
        cross.textContent = !grappling && (held & 32) ? 'Body' : 'Cross';
        low.textContent = away ? 'Knee' : 'Low';
        kick.textContent = toward ? 'Push' : 'Kick';
    }
    function move(event) {
        if (event.pointerId !== stickId) return;
        const rect = stick.getBoundingClientRect();
        const dx = event.clientX - rect.left - rect.width / 2, dy = event.clientY - rect.top - rect.height / 2;
        const radius = rect.width * .29, distance = Math.hypot(dx, dy);
        const scale = radius / Math.max(radius, distance);
        thumb.style.transform = `translate(${dx * scale}px,${dy * scale}px)`;
        direction = 0;
        if (distance > radius * .32) {
            if (Math.abs(dx) > distance * .38) direction |= dx < 0 ? 1 : 2;
            if (Math.abs(dy) > distance * .38) direction |= dy < 0 ? 4 : 8;
        }
        refresh();
    }
    function clear() {
        pointers.clear();
        stickId = null;
        pending = direction = 0;
        thumb.style.transform = '';
        refresh();
    }
    function release(event) {
        if (event.pointerId === stickId) {
            stickId = null;
            direction = 0;
            thumb.style.transform = '';
        } else if (!pointers.delete(event.pointerId)) return;
        refresh();
    }
    for (const pad of root.querySelectorAll('#left, #right')) {
        pad.addEventListener('touchstart', preventDefault, {passive: false});
        pad.addEventListener('touchend', preventDefault, {passive: false});
    }
    for (const control of [stick, ...buttons]) {
        control.onpointerdown = event => {
            if (event.button !== 0 || (control === stick && stickId !== null)) return;
            event.preventDefault();
            control.setPointerCapture(event.pointerId);
            if (control === stick) {
                stickId = event.pointerId;
                move(event);
            } else {
                pointers.set(event.pointerId, +control.dataset.bit);
                refresh();
                pending |= held;
            }
        };
        control.onpointerup = control.onlostpointercapture = release;
        control.onpointercancel = event => { release(event); pending = 0; };
        control.oncontextmenu = preventDefault;
    }
    stick.onpointermove = move;
    window.addEventListener('blur', clear);
    window.addEventListener('resize', clear);
    portrait.addEventListener('change', () => {
        clear();
        command = 0;
    });
    document.addEventListener('visibilitychange', clear);

    const menu = find('#menu'), play = find('#play'), primary = find('.primary'), mode = find('#mode');
    const notice = find('#notice');
    const pause = find('#pause');
    pause.onpointerup = event => {
        if (event.pointerType === 'touch' && !event.isPrimary) pause.click();
    };
    for (const button of root.querySelectorAll('[data-command]')) {
        button.onclick = () => {
            canvas.focus({preventScroll:true});
            clear();
            command = commands[button.dataset.command];
        };
    }
    function guide(show) {
        find('#choices').hidden = show;
        find('#guide').hidden = !show;
    }
    find('#help').onclick = () => guide(true);
    find('#back').onclick = () => guide(false);
    find('#share').onclick = async () => {
        const url = location.origin + location.pathname;
        const local = location.protocol === 'file:' || ['localhost','127.0.0.1','[::1]'].includes(location.hostname);
        try {
            if (local && Module.gameFile) {
                const file = Module.gameFile();
                if (navigator.canShare?.({files:[file]})) {
                    await navigator.share({title:'Combate', files:[file]});
                } else {
                    const link = document.createElement('a');
                    link.href = URL.createObjectURL(file);
                    link.download = file.name;
                    link.click();
                    setTimeout(() => URL.revokeObjectURL(link.href), 30000);
                    notice.textContent = 'Send Combate.html to your friend. Open it in a browser to play.';
                }
            } else if (local) {
                notice.textContent = 'This preview has no public link yet.';
            } else if (navigator.share) {
                await navigator.share({title: 'Combate', url});
            } else {
                await navigator.clipboard.writeText(url);
                notice.textContent = 'Game link copied';
            }
        } catch (error) {
            if (error.name !== 'AbortError') notice.textContent = local ? 'Send the original HTML file instead.' : url;
        }
    };
    const bars = root.querySelectorAll('.life i');
    const meter = options.get('perf') === '1' ? find('#perf') : null;
    const intervals = [];
    let previous = 0, start = 0;
    function resetMeter() {
        intervals.length = 0;
        previous = start = 0;
        meter.hidden = true;
    }
    if (meter) {
        document.addEventListener('visibilitychange', resetMeter);
        window.addEventListener('resize', resetMeter);
        window.addEventListener('blur', resetMeter);
    }
    function label(selector, text) {
        const node = find(selector);
        if (node.textContent !== text) node.textContent = text;
    }
    return {
        portrait,
        presented() {
            if (!meter || play.hidden || document.hidden) return;
            const now = performance.now();
            if (previous) intervals.push(now - previous);
            else start = now;
            previous = now;
            if (now - start < 2000) return;
            intervals.sort((left, right) => left - right);
            const p95 = intervals[Math.ceil(intervals.length * .95) - 1];
            const fps = Math.round(1000 * intervals.length / (now - start));
            meter.textContent = `${fps} FPS · p95 ${p95.toFixed(1)} ms`;
            meter.hidden = false;
            start = now;
            intervals.length = 0;
        },
        read() {
            const input = held | pending;
            pending = 0;
            return input;
        },
        update(paused, training, done, winner, countdown, round, seconds, firstWins, secondWins, firstHealth, secondHealth, muted, forward, tied, hint, first, second) {
            const show = !!(paused || done);
            if (show !== play.hidden) {
                if (meter) resetMeter();
                clear();
                menu.hidden = !show;
                play.hidden = show;
                guide(false);
                notice.textContent = '';
            }
            const result = winner === 2 ? 'Draw' : winner === 0 ? 'You win' : 'You lose';
            if (show) {
                label('#title', !started ? 'COMBATE' : done ? result.toUpperCase() : 'PAUSED');
                label('#subtitle', !started ? 'First to two rounds' : done && hint ? hint : training ? 'Training' : `Round ${round}   ·   ${firstWins} – ${secondWins}`);
                label('.primary', !started ? 'Fight CPU' : done ? 'Rematch' : 'Resume');
                primary.dataset.command = !started ? 'cpu' : done ? 'reset' : 'pause';
                label('#mode', started && training ? 'Fight CPU' : 'Training');
                mode.dataset.command = started && training ? 'cpu' : 'training';
                find('#restart').hidden = !started || !!done;
                find('#swap').hidden = !started;
                label('#sound', muted ? 'Unmute' : 'Mute');
            } else {
                find('#left').hidden = find('#right').hidden = winner >= 0;
                if (!!forward !== facingRight || !!tied !== grappling) {
                    facingRight = !!forward;
                    grappling = !!tied;
                    refresh();
                }
                label('#you', training ? `YOU · ${first}` : `${first}  ${firstWins}/2`);
                label('#rival', training ? `${second} · RIVAL` : `${secondWins}/2  ${second}`);
                label('#clock b', training ? '∞' : String(seconds));
                label('#clock small', training ? 'TRAIN' : `R${round}`);
                bars[0].style.transform = `scaleX(${firstHealth / 100})`;
                bars[1].style.transform = `scaleX(${secondHealth / 100})`;
                label('#call', winner >= 0 ? result : countdown > 32 ? `Round ${round}` : countdown ? 'Ready' : '');
                label('#hint', hint);
            }
            const next = command;
            command = 0;
            if (next && next !== commands.mute) started = true;
            return next;
        }
    };
}
