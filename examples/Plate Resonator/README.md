# Plate Resonator

Press and hold anywhere on the plate to build up charge, then release to
strike it. Try the centre first, then a corner. While the plate rings,
drag the pickup marker to hear how the tone changes.

Increase **Thickness** to raise the pitch or **Damping** to make the sound
fade faster.

The demo combines real-time audio processing with a custom GLX visualisation.
In `instance.cpp`, `OnProcessRt` models 36 ways the plate can vibrate.
Where you strike determines which vibrations you excite. The pickup position
determines how much of each one you hear.

In `view.cpp`, `GLX::SetColourCanvas` draws the plate and the output waveform.
The animation uses the vibration strengths measured by the audio thread
and slows the motion so you can see the patterns as they fade.
