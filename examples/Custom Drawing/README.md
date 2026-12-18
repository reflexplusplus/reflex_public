# Custom Drawing

Drag up or down to twist 21 concentric hexagons into a spiral. At 0% the
rings line up. Drag past zero to reverse the twist.

`GLX::AddPath` builds each outline. The `GLX::SetColourCanvas` callback
caches the coloured vertices and uses `GLX::Rotate` to turn each ring
a little more than the one outside it. The stylesheet draws a blurred
copy behind the sharp outlines to give them a soft glow.
