# Drag and Drop with Property Animations

Hover over a numbered tile to see it grow and shrink. Drag it over the other
row and pause to watch a green outline ripple outwards. Release to move the
tile into that row.

## Property animations

The C++ code in `code/view.cpp` animates properties that the layers in
`resources/styles.glx` use to draw the tiles and rows.

**Tile hover** uses a looping `GLX::PlayList` animation container to play
two size animations in sequence. The first takes `hover_scale` from 100%
to 105% in half a second. The second returns it to 100%. The `Scale`
layers apply this to the tile face and shadow, keeping the number and
neighbouring tiles still.

**Drop target** uses `GLX::Multi` to run two property animations in parallel.
In `StartDropPulse`, animating `pulse_indent` from 0 to −7 expands the
border outwards by 7 pixels while `pulse_colour` fades it to transparent.
A looping `GLX::PlayList` resets both properties before each 1.2-second
ripple.

## Drag and drop

`GLX::StartDragDrop` starts the drag. Listeners display a custom cursor in
the window foreground, animate its opacity as the target changes and remove
it when the drag ends. The destination row starts the ripple on
`kDragDropEnter`, accepts the tile on `kDragDropReceive` and stops the
ripple on `kDragDropLeave`.
