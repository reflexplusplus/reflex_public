# Working with GLX

Start with `reflex doc info Reflex::GLX --root cpp`. For a specific task, use
`reflex doc info "<path>" --root cpp` with a path below.

| Task | Path |
| --- | --- |
| Arrange controls or diagnose overflow | `Reflex::GLX/Layout` |
| Share styles, override colours or bind values | `Reflex::GLX/Styling` |
| Connect the model or diagnose a stale display | `Reflex::GLX/State and Updates` |
| Handle pointer input, focus and keys | `Reflex::GLX/Events` |
| Choose a control | `Reflex::GLX/Widgets` |
| Display text or preserve an edit | `Reflex::GLX/Widgets/Text` |
| Populate a large collection | `Reflex::GLX::VirtualList` |
| Draw custom geometry | `Reflex::GLX/Styling/Canvas` |
| Animate a control | `Reflex::GLX/Animation` |
| Hand background results to the UI | `Reflex::GLX/Threads and Contexts` |
| Find a working example | `Reflex::GLX/Examples` |

For an existing control, trace its construction, stylesheet, input handler and
update path. Identify who owns the value before changing it. Read example C++
alongside its stylesheet and check declarations in the current checkout.
