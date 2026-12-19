window.addEventListener('DOMContentLoaded', () => {
    // navbar and canvas addition, current site is highlighted and set as body id for css
    {
        let html_name = location.href.split("/").pop();
        if (html_name == "" || html_name == "/")
            html_name = "index.html";
        document.body.id = html_name.split(".").at(0) + "-page";

        // add navbar and canvas' to all pages
        let insert = `<canvas id="canvas1"></canvas><canvas id="canvas2"></canvas>`;

        if (document.body.id != "setup-page") {
            insert += String.raw`
<nav>
    <a href="index.html"><span class="rounded-icon">home</span></a>
    <a href="control.html"><span class="rounded-icon">flight</span></a>
    <a href="monitor.html"><span class="rounded-icon">desktop_windows</span></a>
    <a href="settings.html"><span class="rounded-icon">instant_mix</span></a>
</nav>`;
        }
        document.body.innerHTML = insert + document.body.innerHTML;

        for (link of document.querySelectorAll("nav a"))
            if (link.href.split("/").pop() == html_name)
                link.id = "current_page";
    }

    // joysticks and sliders
    {
        let websocket = new WebSocket("ws://purploid.io");
        let websocket_connected = false;

        websocket.onopen = (e) => { console.log('WS connection opened'); }
        websocket.onclose = (e) => { console.log('WS connection closed'); setTimeout(() => { websocket = new WebSocket("ws://purploid.io"); }, 2000); }
        websocket.onmessage = (e) => { console.log('WS got message: ' + e.data); }

        class Joystick {
            constructor(joystick_element) {
                this.joystick_element = joystick_element;
                this.joystick_element.style.cssText += "position:absolute;display:block;border-radius:50%;aspect-ratio:1/1;cursor:pointer;user-select:none;touch-action:none;";

                this.handle = document.createElement("handle");
                this.joystick_element.appendChild(this.handle);
                this.handle.style.cssText = this.joystick_element.style.cssText + "transform:translate(-50%, -50%);pointer-events:none;";

                this.x = this.y = 0.0;
                this.pointer = null;
                this.set_handle_position();

                this.joystick_element.addEventListener("pointerdown", (e) => {
                    if (this.pointer !== null) return;
                    this.pointer = e.pointerId;
                    this.joystick_element.setPointerCapture(e.pointerId);
                    this.on_move(e);
                });
                this.joystick_element.addEventListener("pointermove", (e) => this.on_move(e));
                this.joystick_element.addEventListener("pointerup", (e) => this.on_up(e));
                this.joystick_element.addEventListener("pointercancel", (e) => this.on_up(e));
            }

            set_handle_position() {
                this.handle.style.top = this.y * 50 + 50 + "%";
                this.handle.style.left = this.x * 50 + 50 + "%";
            }

            on_move(e) {
                if (this.pointer !== e.pointerId) return;
                const rect = this.joystick_element.getBoundingClientRect();
                const radius = rect.width / 2;
                this.x = (e.clientX - (rect.left + radius)) / radius;
                this.y = (e.clientY - (rect.top + radius)) / radius;
                if (Math.abs(this.x) < .2)
                    this.x = 0;
                if (Math.abs(this.y) < .2)
                    this.y = 0;
                const dist = Math.hypot(this.x, this.y);
                if (dist > 1) {
                    this.x /= dist;
                    this.y /= dist;
                }
                this.set_handle_position();
            }

            on_up(e) {
                if (this.pointer !== e.pointerId) return;
                this.pointer = null;
                const anim = () => {
                    this.x = this.x * .95;
                    this.y = this.y * .95;
                    if (Math.abs(this.x) < .01)
                        this.x = 0;
                    if (Math.abs(this.y) < .01)
                        this.y = 0;
                    this.set_handle_position();
                    if (Math.abs(this.x + this.y) > 0 && this.pointer == null) requestAnimationFrame(anim);
                }
                requestAnimationFrame(anim);
            }
        }

        const joysticks = [];
        for (const joystick of document.getElementsByTagName("joystick")) {
            joysticks.push(new Joystick(joystick));
        }
    }

    // Matrix Rain Effect
    {
        const fontSize = 18;
        const speed_multiplier = 1.7;
        const spawn_area = 20;
        const spawn_multiplier = 2.0;
        const debug = false;
        const characters = '01010101000111110001010101110001110000011000100001ABCDEFGHIJKLMNOPQRSTUVWXYZ12345678900101010001110001000100111111000100001001abcdefghijklmnopqrstuvwxyz0123456789';

        //Setup canvas 1
        const canvas = document.getElementById("canvas1");
        const ctx = canvas.getContext("2d");
        canvas.width = window.innerWidth;
        canvas.height = window.innerHeight;
        canvas.style = "position: absolute; top: 0; left: 0; width: 100%; height: 100%; z-index: -99;" + (debug == false ? " filter: blur(.5vw); -webkit-filter: blur(.5vw);" : "");

        //Setup canvas 2
        const canvas2 = document.getElementById("canvas2");
        const ctx2 = canvas2.getContext("2d");
        canvas2.width = window.innerWidth;
        canvas2.height = window.innerHeight;
        canvas2.style = "position: absolute; top: 0; left: 0; width: 100%; height: 100%; z-index: -99;" + (debug == false ? " filter: blur(.6vw); -webkit-filter: blur(.6vw);" : "");

        class Trail {
            constructor(x, y, length, speed) {
                this.x = x;
                this.y = y;
                this.length = length;
                this.speed = speed;
                this.characters = [];
                this.characters.unshift(characters.charAt(Math.floor(Math.random() * characters.length)));
                this.ghost = 1;
            }

            update(deltaTime) {
                const oldY = Math.floor(this.y / fontSize);
                this.y += this.speed * fontSize * deltaTime;

                if (oldY != Math.floor(this.y / fontSize)) {
                    this.characters.unshift(characters.charAt(Math.floor(Math.random() * characters.length)));
                    this.characters = this.characters.slice(0, this.length + 1);
                }

                if (this.ghost < 1)
                    this.ghost -= 0.01;
                else if (Math.random() < 0.001)
                    this.ghost -= 0.01;

                if (this.y > canvas.height + (fontSize * this.length) || this.ghost <= 0) {
                    return false;
                }
                return true;
            }
            draw(ctx, ctx2) {
                ctx.textAlign = 'center';
                ctx.textBaseline = 'middle';
                ctx.font = `${fontSize}px monospace`;
                ctx2.fillStyle = `rgba(255, 255, 255, ${this.ghost})`;
                ctx2.textAlign = 'center';
                ctx2.textBaseline = 'middle';
                ctx2.font = `${fontSize}px monospace`;
                this.characters.forEach((char, index) => {
                    ctx.fillStyle = `rgba(10, 121, 10, ${((this.length - index + 1) / this.length) * this.ghost})`;
                    if (index === 0) {
                        ctx2.fillText(char, this.x + fontSize / 2, Math.floor(this.y / fontSize) * fontSize + fontSize / 2);
                    }
                    else {
                        ctx.fillText(char, this.x + fontSize / 2, (Math.floor(this.y / fontSize) - index) * fontSize + fontSize / 2);
                    }
                });
            }
        }

        let lastTime = 0;
        let trails = [];
        let columns = Math.ceil(canvas.width / fontSize);

        for (let i = 0; i < Math.floor(columns / 2); i++) {
            let newx = Math.floor(Math.random() * columns) * fontSize;
            trails.push(new Trail(newx, Math.floor(Math.random() * (Math.floor(canvas.height / fontSize) - 10)) * fontSize, Math.floor(Math.random() * 10) + 5, (Math.random() * 10 + 2) * speed_multiplier));
        }

        function tick(timeStamp) {
            const deltaTime = (timeStamp - lastTime) / 1000;
            const fps = 1 / deltaTime;
            lastTime = timeStamp;

            ctx.clearRect(0, 0, canvas.width, canvas.height);
            ctx2.clearRect(0, 0, canvas2.width, canvas2.height);

            const trails_in_spawn_area = trails.filter(trail => (trail.y - (trail.length * fontSize)) < (fontSize * spawn_area));

            if (trails_in_spawn_area.length < Math.floor((Math.random() * 3 + 2) * (columns / 40) * spawn_multiplier)) {
                for (let i = 0; i < columns; i++) {
                    let newx = Math.floor(Math.random() * columns) * fontSize;
                    if (!trails_in_spawn_area.find(trail => trail.x === newx)) {
                        trails.push(new Trail(newx, Math.floor(Math.random() * -20) * fontSize, Math.floor(Math.random() * 10) + 5, (Math.random() * 10 + 2) * speed_multiplier));
                        break;
                    }
                }
            }

            trails.forEach(trail => {
                trail.draw(ctx, ctx2);
                if (!trail.update(deltaTime)) {
                    trails = trails.filter(t => t !== trail);
                }
            });

            if (debug) {
                ctx.strokeStyle = `rgba(255, 255, 255, 0.03)`;
                ctx.lineWidth = 1;
                for (let i = 0; i < Math.ceil(canvas.width / fontSize); i++) {
                    for (let j = 0; j < Math.ceil(canvas.height / fontSize); j++) {
                        ctx.strokeRect(i * fontSize, j * fontSize, fontSize, fontSize);
                    }
                }

                trails_in_spawn_area.forEach(trail => {
                    ctx.fillStyle = 'rgba(255, 255, 255, 0.08)';
                    ctx.fillRect(trail.x, (Math.floor(trail.y / fontSize) - trail.length) * fontSize, fontSize, (trail.length + 1) * fontSize);
                });

                ctx.fillStyle = 'rgb(153, 153, 153)';
                ctx.fillRect(0, fontSize * spawn_area, canvas.width, 2);

                console.log(fps);

                ctx.clearRect(0, 0, 20 + Math.max(ctx.measureText(`FPS: ${Math.round(fps)}`).width, ctx.measureText(`SPAWN TRAILS: ${Math.floor((Math.random() * 3 + 2) * (columns / 40))}`).width), 30 + fontSize * 2);
                ctx2.clearRect(0, 0, 20 + Math.max(ctx.measureText(`FPS: ${Math.round(fps)}`).width, ctx.measureText(`SPAWN TRAILS: ${Math.floor((Math.random() * 3 + 2) * (columns / 40))}`).width), 30 + fontSize * 2);
                ctx.textAlign = 'left';
                ctx.textBaseline = 'top';
                ctx.fillStyle = `rgb(255, 255, 255)`;
                ctx.fillText(`FPS: ${Math.round(fps)}`, 10, 10);
                ctx.fillText(`SPAWN TRAILS: ${Math.floor((Math.random() * 3 + 2) * (columns / 40))}`, 10, 20 + fontSize);
            }

            requestAnimationFrame(tick);
        }
        tick(0);

        window.addEventListener('resize', () => {
            canvas.width = window.innerWidth;
            canvas.height = window.innerHeight;
            canvas2.width = window.innerWidth;
            canvas2.height = window.innerHeight;
            ctx.clearRect(0, 0, canvas.width, canvas.height);
            ctx2.clearRect(0, 0, canvas2.width, canvas2.height);
            columns = Math.ceil(canvas.width / fontSize);
        });
    }
});