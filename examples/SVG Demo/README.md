# SVG Demo

Click to open an SVG file and display it as vector graphics. Right-click
to clear the drawing.

The example uses `GLX::ShowFileDialog` to choose a file, reads its XML
with `Data::DecodePropertySet` and decodes the SVG into coloured geometry
at the canvas size.
