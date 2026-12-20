window.addEventListener('DOMContentLoaded', () => {
    let websocket;
    let websocket_connected = false;
    let html_name = location.href.split("/").pop();
    if (html_name == "" || html_name == "/")
        html_name = "index.html";
    console.log("Current page: " + html_name);
    // navbar and canvas addition, current site is highlighted and set as body id for css
    {
        document.body.id = html_name.split(".").at(0) + "-page";

        // add navbar and canvas' to all pages
        let insert = `<canvas id="canvas1"></canvas><canvas id="canvas2"></canvas>`;

        if (document.body.id != "setup-page") {
            insert += String.raw`
<nav class="prevent-select">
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

    // setup websocket connection for selected pages
    if (html_name == "control.html" || html_name == "monitor.html" || html_name == "settings.html") {
        function connect_websocket() {
            websocket = new WebSocket("ws://purploid.io");

            websocket.onopen = (e) => { console.log('WS connection opened'); websocket_connected = true; };
            websocket.onclose = (e) => { console.log('WS connection closed'); websocket_connected = false; setTimeout(() => { connect_websocket }, 2000); };
        }
        connect_websocket();
    }

    // control-page: instantiate joysticks and sliders and transmit 
    if (html_name == "control.html") {
        class Joystick {
            constructor(joystick_element) {
                this.joystick_element = joystick_element;
                this.joystick_element.style.cssText += "position:absolute;display:block;border-radius:50%;cursor:pointer;user-select:none;touch-action:none;";
                this.joystick_element.classList.add("prevent-select");
                this.handle = document.createElement("handle");
                this.joystick_element.appendChild(this.handle);
                this.handle.style.cssText = "position:absolute;display:block;border-radius:50%;transform:translate(-50%,-50%);user-select:none;pointer-events:none;touch-action:none;";
                this.handle.classList.add("prevent-select");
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
                this.pos_changed = true;
            }

            set_handle_position() {
                this.pos_changed = true;
                this.handle.style.left = this.x * 50 + 50 + "%";
                this.handle.style.top = this.y * 50 + 50 + "%";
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
                    this.x = this.x * .8;
                    this.y = this.y * .8;
                    if (Math.abs(this.x) < .01)
                        this.x = 0;
                    if (Math.abs(this.y) < .01)
                        this.y = 0;
                    this.set_handle_position();
                    if ((Math.abs(this.x) + Math.abs(this.y)) > 0 && this.pointer == null) requestAnimationFrame(anim);
                }
                requestAnimationFrame(anim);
            }
        }

        const joysticks = [];
        for (const joystick of document.getElementsByTagName("joystick")) {
            joysticks.push(new Joystick(joystick));
        }

        setInterval(() => {
            const pitch_roll = joysticks.find((joystick) => { if (joystick.joystick_element.id == "pitch_roll") return true; });
            const throttle_yaw = joysticks.find((joystick) => { if (joystick.joystick_element.id == "throttle_yaw") return true; });

            // send all joystick control data merged via websocket
            if (websocket_connected && (pitch_roll.pos_changed || throttle_yaw.pos_changed)) {
                pitch_roll.pos_changed = throttle_yaw.pos_changed = false;
                websocket.send(JSON.stringify({ msg: "set_control", "roll": pitch_roll.x, "pitch": -pitch_roll.y, "yaw": throttle_yaw.x, "throttle": -throttle_yaw.y }));
            }
        }, 100);
    }

    // monitor-page: update displayed data
    if (html_name == "monitor.html") {
        let bmp180 = { pressure: "...", altitude: "...", temperature: "..." };
        let mpu6050 = { gyroscope: { roll: "...", pitch: "...", yaw: "..." }, accelerometer: { x: "...", y: "...", z: "..." }, temperature: "..." };
        let drone = { orientation: { roll: "...", pitch: "...", yaw: "..." } };
        let elements = ["monitor-bmp180-pressure", "monitor-bmp180-altitude", "monitor-bmp180-temperature", "monitor-mpu6050-gyroscope", "monitor-mpu6050-accelerometer", "monitor-mpu6050-temperature", "monitor-drone-orientation"];
        for (let i = 0; i < elements.length; i++) {
            elements[i] = document.getElementById(elements[i]);
        }
        console.log(elements);

        websocket.onmessage = (e) => {
            console.log('WS got message: ' + e.data);
            let data;
            try { data = JSON.parse(e.data); } catch { return; }
            if (data.msg !== "update_monitor")
                return;

            if (data.bmp180) bmp180 = data.bmp180;
            if (data.mpu6050) mpu6050 = data.mpu6050;
            if (data.drone) drone = data.drone;

            elements[0].textContent = Number.parseFloat(bmp180.pressure).toFixed(0) + " hPa";
            elements[1].textContent = Number.parseFloat(bmp180.altitude).toFixed(0) + " m";
            elements[2].textContent = Number.parseFloat(bmp180.temperature).toFixed(1) + " °C";
            elements[3].textContent = `roll: ${Number.parseFloat(mpu6050.gyroscope.roll).toFixed(1)}, pitch: ${Number.parseFloat(mpu6050.gyroscope.pitch).toFixed(1)}, yaw: ${Number.parseFloat(mpu6050.gyroscope.yaw).toFixed(1)}`;
            elements[4].textContent = `x: ${Number.parseFloat(mpu6050.accelerometer.x).toFixed(1)}, y: ${Number.parseFloat(mpu6050.accelerometer.x).toFixed(1)}, z: ${Number.parseFloat(mpu6050.accelerometer.x).toFixed(1)}`;
            elements[5].textContent = Number.parseFloat(mpu6050.temperature).toFixed(1) + " °C";
            elements[6].textContent = `roll: ${Number.parseFloat(drone.orientation.roll).toFixed(1)}, pitch: ${Number.parseFloat(drone.orientation.pitch).toFixed(1)}, yaw: ${Number.parseFloat(drone.orientation.yaw).toFixed(1)}`;;

            console.log(elements);
        };
    }

    // settings-page: tune pid
    if (html_name == "settings.html") {
        let pid_data = { msg: "set_pid_constants", roll: { p: "...", i: "...", d: "...", }, pitch: { p: "...", i: "...", d: "...", }, yaw: { p: "...", i: "...", d: "...", } }

        function update_inputs(get_set) {
            const axes = ["roll", "pitch", "yaw"];
            const terms = ["p", "i", "d"];
            const rows = document.querySelectorAll("#pid-tuning-values tr");

            axes.forEach((axis, a) => {
                const inputs = rows[a + 1].querySelectorAll("input");
                terms.forEach((term, t) => {
                    if (get_set) // write to inputs
                        inputs[t].valueAsNumber = pid_data[axis][term];
                    else if (!isNaN(inputs[t].valueAsNumber))   // read from inputs
                        pid_data[axis][term] = inputs[t].valueAsNumber;
                });
            });

            console.log(pid_data);
        };

        document.getElementById("pid-update").onclick = () => {
            update_inputs(false);
            pid_data.msg = "set_pid_constants";
            pid_data.save_permanently = document.getElementById("pid-save-permanently").checked;
            document.getElementById("pid-save-permanently").checked = false;
            websocket.send(JSON.stringify(pid_data));
        }

        websocket.onmessage = (e) => {
            console.log('WS got message: ' + e.data);
            let data;
            try { data = JSON.parse(e.data); } catch { return; }
            if (data.msg != "send_pid_constants")
                return;

            pid_data = data;
            update_inputs(true);
        }

        websocket.onopen = (e) => {
            console.log('WS connection opened');
            websocket_connected = true;
            websocket.send(JSON.stringify({ msg: "get_pid_constants" }));
        };
    }

    // Matrix Rain Effect
    {
        fontSize = window.innerWidth / 60;
        if (fontSize < 16)
            fontSize = 16;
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
        canvas.style = "position: absolute; top: 0; left: 0; width: 100%; height: 100%; z-index: -99;" + (debug == false ? " filter: blur(calc(.5 * var(--s))); -webkit-filter: blur(calc(.5 * var(--s)));" : "");

        //Setup canvas 2
        const canvas2 = document.getElementById("canvas2");
        const ctx2 = canvas2.getContext("2d");
        canvas2.width = window.innerWidth;
        canvas2.height = window.innerHeight;
        canvas2.style = "position: absolute; top: 0; left: 0; width: 100%; height: 100%; z-index: -99;" + (debug == false ? " filter: blur(calc(.6 * var(--s))); -webkit-filter: blur(calc(.6 * var(--s)));" : "");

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
            fontSize = window.innerWidth / 60;
            if (fontSize < 16)
                fontSize = 16;
            columns = Math.ceil(canvas.width / fontSize);
        });
    }
});