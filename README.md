# KerrBall: Relativistic Black Hole Raytracer (beta v1.2)

This software allows you to render the gravitational lensing as well as a thin accretion disk around a Black Hole using Einstein's General Theory of Relativity and Schwarzschild's derived metric. (The name "Kerr" is in the name, but it hasn't been yet implemented. Hence "beta").

![Kerrball Black Hole Render](example_media/blackhole.png)

## How it works

KerrBall is a raytracer, which basically means that it traces the trajectories of photons to mimic a camera sensor collecting photons. Instead of generating infinite photons from infinite points and seeing which photons arrive at the camera sensor, raytracers tend to "shoot" photons out of the sensor to see what they would hit. This doesn't alter the image in any way, as time is reversible.

## Physical Accuracy

KerrBall uses the RK4 method to evaluate the differential equations of the geodesics in the Schwarzschild spacetime. This method is way slower than real-time GPU shaders for Black Holes, you'd see in Blender for example, but it reduces rounding errors and produces better accuracy. This allows us to resolve many layers of the infinitely recurring photon rings near the shadow of a Black Hole

![Photon Ring](example_media/blackhole_photonring_7k.png)

## Physics and Physical Models

- The raytracer uses the geodesic equation with substituted Christoffel Symbols for the Schwarzschild-spacetime.
- Gravitational redshift is simulated using standard textbook formulas. Although the actual image redshift is broadly imitated by an sRGB transformation (the function is accordingly called fakeRedshift())
- The accretion disk's texture is modelled using fractal noise provided by FastNoiseLite.h. The settings and details are in the source code in src/renderer.cpp
- The accretion disk's temperature shade is made using the Shakura-Sunyaev thin-disk model while the on-screen hues blackbody are approximated using Tanner Helland's blackbody approximation.
- The camera velocity is not accounted for. Each frame in a video assumes stationary velocity. Basically it's a composite of still images. It's a feature for later.


## How did I even get this idea?

This idea started in august 2026 where I unironically stumbled upon Black Hole edits and became inspired to make my own raytracer. As I had previous experience with General Relativity (because I was a curious lil guy), I then proceeded to re-learn the core ideas and the mathematics behind it but I gave up shortly after. For a couple of months a directory named "bhs", standing for "Black Hole Simulator", was collecting dust inside my file tree. Then in november I wanted to hand something in for a German youth science competition, "Jugend Forscht", and I found this "bhs" directory. I thought that I could maybe do some research involving Black Holes as I've already made a Black Hole simu-... then I remembered that I never really started. Around december 16th I started working on the project while I was, again, re-learning a lot of the physics. With some free days in between I achieved my first semi-professional looking render on december 26th during my trip to Poland. 


## How to use this

Download the right executable for your system and run it.

## Config file

If it doesn't exist yet, the executable will generate a default configuration (config) file. The syntax is already explained inside the default config file, however there are a few details missing.

- The camera points to the +x direction by default. So dir = (0, 0, 0) points straight at the black hole if the camera is positioned at (-x, 0, 0) where x > rs = 2M
- The unit to all positions is M (the mass of the black hole) since rs = 2M which is per default 2 (as M = 1). So if something is in the distance 2 from the origin it's sitting right at the event horizon
- All velocities are given in [unit] per second (e.g. degrees per second or M per second). Second refers to the seconds of the video.
