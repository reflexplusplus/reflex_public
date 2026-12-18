# Layout Explorer

Start by clicking **Add Child** to place your first tile in the empty layout.
Use **Container** to arrange the tiles and **Content** to edit the selected
tile. Drag the lower-right corner of the preview to resize it.

You can also load an example from the **Preset** menu. Reopening the app
restores your layout and where you were editing.

## Try it

1. Click **Add Child** again to create B. Select B and turn on **Flex**
   to give it the spare width. Turn on **Flex** for A too and watch the
   two tiles share the extra space as you resize the preview.
2. Enable **Guides**. Green shows padding and amber shows margins. Try
   `8` for all sides, `16,8` for horizontal and vertical spacing, or
   `16,8,4,0` for left, top, right and bottom.
3. Set B's **Max Size** to `160,None` to limit its width
   only. One value sets both dimensions. Use `None` to remove both limits.
   Conflicting size limits restore the previous value and mark the field in red.
4. Compare **Float** with **Absolute**. A far anchor follows the edge as
   you resize the container. An absolute position stays fixed.
5. Choose **Wrapped** and narrow the frame. Children flow horizontally
   onto new rows at their own size. Switch back to **Standard** to restore
   the individual positioning controls.
6. Double-click B or select it and click **Enter B** below the preview.
   Click **Add Child** to create a tile inside B.
   Click **B** in the breadcrumb to rename it. Press Enter to save or Escape
   to cancel. Clear the name to restore the automatic label.

The **Child** menu can select covered or clipped tiles. **Send Bottom**
moves the selection to the start of the child list and **Send Top** moves
it to the end. This changes both inline order and stacking order.

Click an earlier breadcrumb or press Escape to return to a parent. Deleting a child
also removes its descendants. **Reset** returns to an empty layout. Both Reset
and preset changes discard edits.

## Reading the example

- [presets.cfg](resources/presets.cfg) defines the menu order, names and
  layouts. [AppImpl](code/app.cpp) deep-copies the selected preset and saves
  the edited tree in the app's Bootstrap session.
- [ViewImpl](code/view.cpp) saves the breadcrumb path, active depth, selection
  and preview size at each level, and Guides visibility. It follows child
  indices through the restored tree to reconnect the breadcrumbs.
- `ViewImpl::Populate` recursively creates real GLX objects. Each object
  has a position in its parent and its own layout for its children.
  Stretch is a float with Fit selected on both axes.
- The inspector edits base sizes. Text inside each tile reports its computed
  size when there is space. Fit can override the cross-axis size, and flex
  can change the size along the flow axis.

## Build

With the SDK installed, run `reflex generate` in this directory.
On Windows open `projects/windows/Layout Explorer.sln` and build Debug x64.
Launch from PowerShell with

```powershell
.\output\windows\Debug\x64\LayoutExplorer\LayoutExplorer.exe --terminate-on-assert
```

For the browser build, run `reflex build web release`.
