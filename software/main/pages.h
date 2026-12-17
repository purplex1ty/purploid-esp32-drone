#include "Arduino.h"

namespace drone {
  namespace server {
    namespace pages {
      const char* index_html = R"(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <script src="script.js"></script>
    <link rel="stylesheet" href="style.css">
    <link rel="icon" href="data:,">
    <title>Purploid-ESP32-Drone</title>
</head>
<body>
    <canvas id="canvas1"></canvas>
    <canvas id="canvas2"></canvas>
    <h1>Welcome!</h1> 
</body>
</html>)";
      const char* captive_portal_html = R"(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <script src="script.js"></script>
    <link rel="stylesheet" href="style.css">
    <link rel="icon" href="data:,">
    <title>Purploid-Setup</title>
</head>
<body>
    <canvas id="canvas1"></canvas>
    <canvas id="canvas2"></canvas>
    <h1>Welcome!</h1> 
    <p>To start with the purploid-drone, click <a href="http://purploid.io" target="_blank" rel="noopener noreferrer">here</a> (or open it manually: http:/&zwnj;/purploid&zwnj;.io)</p>
    <script>
        if (!window.location.search.includes("done")) { setTimeout(() => { window.location.replace("http://purploid.io/setup.html?done"); }, 100); }
    </script>
</body>
</html>)";
      const char* style_css = R"(
* {
    margin: 0;
    padding: 0;
    font-family: system-ui, -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, Oxygen, Ubuntu, Cantarell, 'Open Sans', 'Helvetica Neue', sans-serif;
    color: white;
}
body {
    background-color: black;
}
h1 {
    margin-top: 10vh;
    margin-bottom: 3vh;
    text-align: center;
    color: white;
    font-size: 10vw;
}
p {
    text-wrap: wrap;
    text-align: center;
    font-size: 4vw;
    margin-block: 4vw;
}
a {
    text-decoration: none;
    color: grey;
}
)";

      const char* script_js = R"(
window.addEventListener('DOMContentLoaded', () => {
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
        canvas.style = "position: absolute; top: 0; left: 0; width: 100%; height: 100%; z-index: -99;" + (debug == false ? " filter: blur(1.6px); -webkit-filter: blur(1.6px);" : "");

        //Setup canvas 2
        const canvas2 = document.getElementById("canvas2");
        const ctx2 = canvas2.getContext("2d");
        canvas2.width = window.innerWidth;
        canvas2.height = window.innerHeight;
        console.log(canvas.style);
        canvas2.style = "position: absolute; top: 0; left: 0; width: 100%; height: 100%; z-index: -99;" + (debug == false ? " filter: blur(2.6px); -webkit-filter: blur(2.6px);" : "");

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
        // let lastWidth = window.innerWidth;
        // let lastHeight = window.innerHeight;

        function tick(timeStamp) {
            // if (lastWidth != window.innerWidth || lastHeight != window.innerHeight) {
            //     canvas.width = window.innerWidth;
            //     canvas.height = window.innerHeight;
            //     canvas2.width = window.innerWidth;
            //     canvas2.height = window.innerHeight;
            //     ctx.clearRect(0, 0, canvas.width, canvas.height);
            //     ctx2.clearRect(0, 0, canvas2.width, canvas2.height);
            //     columns = Math.ceil(canvas.width / fontSize);
            // // }
            // lastWidth = window.innerWidth;
            // lastHeight = window.innerHeight;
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

    // Section button links
    {
        const sections = document.querySelectorAll("#sections > div");
        sections.forEach((section, index) => {
            const section_buttons = section.querySelectorAll("[class^=section_]");
            const next_button = section.querySelector(".next_section");
            const previous_button = section.querySelector(".previous_section");
            section_buttons.forEach(button => {
                const jump_section = Array.from(sections).find(s => s.id === button.className.split(" ").find(c => c.startsWith("section_")).slice(8));
                console.log(jump_section);
                if (jump_section) {
                    button.addEventListener('click', () => {
                        section.style.opacity = "0";
                        section.style.scale = "0";
                        jump_section.style.opacity = "1";
                        jump_section.style.scale = "1";
                    });
                }
                else
                    console.log("No jump section found with id: " + jump_section_name);
            });
            if (next_button) {
                next_button.addEventListener('click', () => {
                    section.style.opacity = "0";
                    section.style.scale = "0";
                    sections[index + 1].style.opacity = "1";
                    sections[index + 1].style.scale = "1";
                });
            }
            if (previous_button) {
                previous_button.addEventListener('click', () => {
                    section.style.opacity = "0";
                    section.style.scale = "0";
                    sections[index - 1].style.opacity = "1";
                    sections[index - 1].style.scale = "1";
                });
            }
        });
        sections[0].style.opacity = "1";
        sections[0].style.scale = "1";
    }
});)";
    }
  }
}