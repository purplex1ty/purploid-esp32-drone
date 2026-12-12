---
title: "purploid-esp32drone"
github: "https://github.com/purplex1ty/purploid-esp32-drone"
description: "my own drone using parts of an old damaged one with better batteries, an esp32 mcu and my own code to learn! Also using 3d printed parts fabricated by my friend"
created_at: "2026-12-12"
total_time: "10h"
---

# December 12, 2026: wired altitude sensor, mpu and motor controller to esp32
<!-- fabricate:entry 6046 -->

I wired all things up, looked up specs, used old code and some libraries to test if everything works, rewired everything so it was cleaner and I could have sepereate motor speeds (4 motors) even if the controller just had 4 h-bridges (l293d chip, normally you need 2 bridges per motor). This worked by having one bridge per motor, so I cant control direction (which I dont need). Then I wrote my own library for reading the bmp180 (barometer) and mpu6050 (mpu) because the adafruit ones where to much boilerplate (they even had to implement their own i2c and unified sensor class probably because they want u to use their libs for everything)

![](https://fabricate.hackclub-assets.com/d53acfc3d0d73437e17023cf859b78e5e66e4ff515b08533345a8c9cb6edd67c/image-jpeg/da3a4fce-d935-4758-8c99-e3eac0084d20-1.jpg)
![](https://fabricate.hackclub-assets.com/ea4800512faef6fa96bd1411ba9dccd910f3fff815932bcaf2155b9a58548d3a/image-jpeg/99712898-bedd-414d-8dce-d635148e7d66-1.jpg)
![](https://fabricate.hackclub-assets.com/dae734c4b847cdde12c323c07bcfb607fc2e863921bc73e7e6c860455c221e0c/image-jpeg/9438c407-bdb6-4d47-b7b1-9aa5b3861411-2.jpg)

**Total time spent: 4h**

# December 12, 2026 (entry 2): set up platform io, coded pid-controller and sensor fusion
<!-- fabricate:entry 6047 -->

I set up platform io (and of course i didnt stick with the default project layout with its folders, instead I created my own :( ). Then I copied and tested all previous code over in vs code (with platformio, beforehand I used arduino ide). I coded a sensor fusion loop which reads gyro and accelerometer and uses a complementary filter to get better results. Next I made a pid controller for it, added debugging (serial monitor) inputs and tested the pid and tweaked it. Now I'm gonna have to w8 for my friend to help me design the 3d print and finally print some test parts.

![](https://fabricate.hackclub-assets.com/5c71e6fe7d2aed819d21f67e08d83e85b17d6d9e99a4235444367c471ba11527/image-png/Screenshot%202026-12-12%20160639.png)

**Total time spent: 6h**
