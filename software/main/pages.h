#pragma once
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
    <link
        href="https://fonts.googleapis.com/css2?family=Material+Symbols+Rounded:opsz,wght,FILL,GRAD@20..48,100..700,0..1,-50..200&icon_names=home,desktop_windows,instant_mix,flight"
        rel="stylesheet" />
    <title>Purploid-ESP32-Drone</title>
</head>

<body>
    <canvas id="canvas1"></canvas>
    <canvas id="canvas2"></canvas>
    <nav>
        <a href="http://purploid.io/index.html"><span class="material-symbols-rounded">home</span></a>
        <a href="http://purploid.io/control.html"><span class="material-symbols-rounded">flight</span></a>
        <a href="http://purploid.io/monitor.html"><span class="material-symbols-rounded">desktop_windows</span></a>
        <a href="http://purploid.io/settings.html"><span class="material-symbols-rounded">instant_mix</span></a>
    </nav>
    <h1>Welcome!</h1>
    <p>Nice to have you here, here's a quick overview over the pages:</p>
    <table id="table-pages">
        <tr>
            <td><span class="material-symbols-rounded">home</span></td>
            <td>Home</td>
            <td>This page with basic setup instructions</td>
        </tr>
        <tr>
            <td><span class="material-symbols-rounded">flight</span></td>
            <td>Control</td>
            <td>Control the drone</td>
        </tr>
        <tr>
            <td><span class="material-symbols-rounded">desktop_windows</span></td>
            <td>Monitor</td>
            <td>Monitor collected data</td>
        </tr>
        <tr>
            <td><span class="material-symbols-rounded">instant_mix</span></td>
            <td>Settings</td>
            <td>Tune the values to stabilize flight</td>
        </tr>
    </table>
    <h2>Recommended Actions:</h2>
    <table id="table-recommended-actions">
        <tr>
            <td>Tune the PID settings</td>
            <td>(Settings)</td>
        </tr>
        <tr>
            <td>Try a first flight</td>
            <td>(Control)</td>
        </tr>
        <tr>
            <td>Check altitude, orientation or other logs</td>
            <td>(Monitor)</td>
        </tr>
        <tr>
            <td>Visit the repository</td>
            <td>(click <a href="https://github.com/purplex1ty/purploid-esp32-drone">here</a>)</td>
        </tr>
    </table>
</body>
)";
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
        if (!window.location.search.includes("done")) { setTimeout(() => { window.location.replace("http://purploid.io/setup.html?done"); }, 200); }
    </script>
</body>
</html>
)";
      const char* style_css = R"(
* {
    margin: 0;
    padding: 0;
    font-family: system-ui, -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, Oxygen, Ubuntu, Cantarell, 'Open Sans', 'Helvetica Neue', sans-serif;
    color: #8914c0;
}

body {
    margin-left: min(8vw, 8vh);
    margin-right: min(4vw, 4vh);
    background-color: black;
}

nav {
    background-color: #1200237b;
    border-top: 3px solid #120023;
    backdrop-filter: blur(5px);
    display: flex;
    align-items: center;
    padding: min(4vw, 6vh) min(6vw, 4vh);
    justify-content: space-between;
    position: fixed;
    bottom: 0;
    left: 0;
    right: 0;

    a {
        height: min(14vw, 14vh);

        span {
            color: #004824;
            font-size: min(14vw, 14vh) !important;
            font-variation-settings:
                'FILL' 0,
                'wght' 400,
                'GRAD' 0,
                'opsz' 24;
        }
    }

    a#current_page span {
        color: #17c03e;
        text-shadow: #17c03e 0 0 min(4vw, 4vh);
        font-variation-settings: 'wght' 600;
    }
}

@media (orientation: landscape) {
    nav {
        right: unset;
        top: 0;
        flex-direction: column;
    }

    body {
        margin-left: 30vh;
    }
}

#setup-page {
    p {
        text-align: center;
        margin-inline: 10vw;
    }

    a {
        text-decoration: none;
        color: grey;
    }
}

h1 {
    margin-top: min(5vw, 5vh);
    margin-bottom: min(5vw, 5vh);
    text-align: center;
    font-size: min(13vw, 13vh);
    color: #1ecc46;
}

h2 {
    color: #1ecc46;
}

p {
    font-size: min(4vw, 4vh);
}

#index-page {
    #table-pages {
        margin-left: min(3vw, 3vh);
        margin-block: min(6vw, 6vh);
        font-size: min(3vw, 3vh);

        td:nth-child(1) {
            width: min(9vw, 9vh);
        }

        td:nth-child(2) {
            font-weight: 700;
            width: min(15vw, 15vh);
        }

        td:nth-child(3) {
            text-wrap-mode: nowrap;
        }

        tr {
            display: flex;
            align-items: center;
        }
    }

    #table-recommended-actions {
        margin-left: min(3vw, 3vh);
        margin-block: min(6vw, 6vh);
        font-size: min(3vw, 3vh);

        tr {
            height: min(5vw, 5vh);
        }

        td:nth-child(1) {
            width: min(65vw, 65vh);
        }
        td:nth-child(2) {
            font-weight: 700;
        }
    }
}
)";

      const char* script_js = R"(

window.addEventListener('DOMContentLoaded', () => {
    // set body id dependent on page and highlight current page link in navbar
    {
        const html_name = location.href.split("/").pop();
        console.log(html_name);
        document.body.id = html_name.split(".").at(-2) + "-page";
        console.log(document.body.id);

        for (link of document.querySelectorAll("nav a")) {
            if (link.href == "http://purploid.io/" + html_name)
                link.id = "current_page";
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
    // {
    //     const sections = document.querySelectorAll("#sections > div");
    //     sections.forEach((section, index) => {
    //         const section_buttons = section.querySelectorAll("[class^=section_]");
    //         const next_button = section.querySelector(".next_section");
    //         const previous_button = section.querySelector(".previous_section");
    //         section_buttons.forEach(button => {
    //             const jump_section = Array.from(sections).find(s => s.id === button.className.split(" ").find(c => c.startsWith("section_")).slice(8));
    //             console.log(jump_section);
    //             if (jump_section) {
    //                 button.addEventListener('click', () => {
    //                     section.style.opacity = "0";
    //                     section.style.scale = "0";
    //                     jump_section.style.opacity = "1";
    //                     jump_section.style.scale = "1";
    //                 });
    //             }
    //             else
    //                 console.log("No jump section found with id: " + jump_section_name);
    //         });
    //         if (next_button) {
    //             next_button.addEventListener('click', () => {
    //                 section.style.opacity = "0";
    //                 section.style.scale = "0";
    //                 sections[index + 1].style.opacity = "1";
    //                 sections[index + 1].style.scale = "1";
    //             });
    //         }
    //         if (previous_button) {
    //             previous_button.addEventListener('click', () => {
    //                 section.style.opacity = "0";
    //                 section.style.scale = "0";
    //                 sections[index - 1].style.opacity = "1";
    //                 sections[index - 1].style.scale = "1";
    //             });
    //         }
    //     });
    //     sections[0].style.opacity = "1";
    //     sections[0].style.scale = "1";
    // }
});
)";
    }
  }
}