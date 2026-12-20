# KerrBall: Relativistic Black Hole Raytracer (beta v1.0)

This software allows you to render the optical effects of gravitational lensing around a Black Hole using Einstein's General Theory of Relativity and Schwarzschild's derived metric.

![Kerrball Black Hole Render](media/blackhole_1920x1080.png)

## How it works

KerrBall is a raytracer, which basically means that it traces the trajectories of photons to mimic a camera sensor collecting photons. Instead of generating infinite photons from infinite points and seeing which photons arrive at the camera sensor, raytracers tend to "shoot" photons out of the sensor to see what they would hit. This doesn't alter the image in any way, as time is reversible.

## Physical Accuracy

KerrBall uses the RK4 method to evaluate the differential equations of the geodesics in the Schwarzschild spacetime. This method is way slower than real-time GPU shaders for Black Holes, you'd see in Blender for example, but it reduces rounding errors and produces better accuracy. This allows us to resolve many layers of the infinitely recurring photon rings near the shadow of a Black Hole

![Photon Ring](media/blackhole_photonring_7k.png)


## How to use this

(not yet implemented)
