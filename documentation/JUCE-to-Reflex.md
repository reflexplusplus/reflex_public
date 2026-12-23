# Porting a JUCE audio plugin to Reflex++

A practical guide for a first C++ port · December 2026

For a quick lookup, see [Appendix 1. Common JUCE components and features](#appendix-1-common-juce-components-and-features).

## First decide how much to port

**Do you want to move just the UI to Reflex, or the UI and the application model together?**

JUCE covers a broad range of needs, from windowing and application state to audio processing and plugin hosting. Reflex focuses on UI and application development. There’s no one-to-one correspondence between the two frameworks, and you can choose where to draw the boundary for your product.

### UI only

If your processor, parameter system and session handling already work well, you can keep them in JUCE and build the new editor in GLX. A JUCE component hosts the Reflex view. Connect control gestures to the existing JUCE parameters and feed current values and display data back to the view. This keeps one authoritative model and lets you change the interface independently of the sound and session format.

The [JUCE integration example](https://github.com/reflexplusplus/reflex_juce_integration) demonstrates the window bridge in a standalone JUCE application. JUCE owns startup and links Reflex as a library. In `MainComponent.cpp`, the component embeds a native Reflex window when its JUCE peer becomes available, handles peer recreation and accounts for display scaling on resize. The GLX hierarchy lives in `reflex_view_demo.cpp`.

For a plugin, adapt that bridge to the lifetime of the JUCE editor and connect it to your processor. The example covers embedding. The parameter bindings and plugin lifecycle are yours to supply. For this route, start with [UI principles](#ui-principles-in-reflex) and [the editor walkthrough](#6-port-the-juce-editor-to-glx). Keep the JUCE host and state paths when following the verification checklist.

### UI and application model

Choose this route if you also want Reflex to manage the plugin lifecycle, parameter transport and session infrastructure. Your plugin instance owns the application model, and the GLX editor presents it. The rest of this guide follows this route using the **cpp_audioplugin** template. SDK paths are relative to the SDK root.

**The audio engine is a separate decision.** If the product relies heavily on JUCE’s audio processing facilities, you can keep the relevant JUCE modules behind the engine interface. For example, a Reflex plugin can pass its channel buffers to an existing JUCE filter chain and translate parameter values at that boundary. This lets you verify the new model and editor against a familiar engine before deciding whether replacing any DSP is worthwhile.

## The shift in mental model

JUCE gives you considerable freedom in how you connect an `AudioProcessor`, its editor and the objects that listen to them. Reflex is more opinionated about which parts of an application can depend on one another and when work happens. That difference is most visible when a familiar JUCE idiom has no direct equivalent.

A useful way to approach the port is to follow one behaviour through the original code. **Who owns the value? Who needs to see each change? When can they safely act on it?** The answers often lead to a different division of work, even when the finished plugin looks and sounds exactly the same.

### The model can stand on its own

Start with the processor running in a host that never opens an editor. Can it restore a session, respond to automation, produce the right audio and save the result? Now open two instances, close one editor mid-gesture and reopen it. Those two sequences tell you where most of the state belongs.

Consider the solo button on an EQ band. The button lives in the editor, but solo affects the sound. Closing the editor should leave the same band playing. The plugin instance therefore owns the solo selection, the engine uses it to decide which bands to process, and each new editor reads it to decide which button to light. Whether solo belongs in a saved preset is a separate product decision.

This separation also applies to application features with no audio component. A document can remember a selected item by ID. The editor can use that ID to find and highlight a row. The document never needs to hold a row widget, even as an optional reference.

Reflex gives this dependency a concrete lifetime. Modules start in dependency order and shut down in reverse order. A host may use the processing side without ever starting the UI. Even an empty reference can depend on a module's null object, so the choice of member type can introduce a dependency before any code tries to display a window.

### Each consumer has its own timing requirements

Imagine the host sweeps a band's frequency several times during one display frame. The audio engine may need every change at its sample offset. The graph needs the latest curve when it next draws. An undo history might group an entire user drag into one edit. None of those consumers can infer everything it needs from the fact that a value changed.

In a JUCE project, a parameter listener may be the point where all three paths begin. A synchronous listener runs on the caller's thread, so every subscriber has to know what work is safe there. As more features subscribe, it becomes harder to see how much work a change can trigger on the audio thread.

Bootstrap separates these paths. Timed events preserve the sequence of changes. Group flags let the processor update related calculations together when only the latest settings matter. The editor observes model changes on its own clock. This keeps the cost of processing automation independent of how many controls happen to be visible. For data you share outside those facilities, the application still owns the handoff between threads.

If your JUCE project already has a self-contained engine and an independent editor, much of this design will carry over directly. If component callbacks also coordinate processing, persistence or undo, separating those responsibilities may be the largest part of the port. Allow for that work when estimating the migration.

## UI principles in Reflex

**The biggest change for many JUCE editors is how layout works.** Drawing a new knob usually affects one control. Changing the size of that knob can affect every control in its row, the height of the panel, the space available to the display above it and the minimum usable window size. In a large editor, keeping all those relationships correct through successive design changes can take more work than drawing the controls.

### Content helps determine layout

In a typical JUCE `resized()` implementation, a parent carves up its bounds and assigns rectangles to children. In GLX a change of font in a child can change the space its parent requests. When translating a layout, decide which regions may grow and where that growth should stop. A preset menu can grow to its longest caption, while a gain readout should stay steady as the value passes through zero.

See **Measuring and placing children** in `reflex doc info Reflex::GLX/Layout --root cpp` for the two stages of layout.

### Give each component a local responsibility

A transport bar arranges its buttons and applies their styles. A waveform display maps time to local coordinates. Their parent decides where the bar goes and how much space the waveform gets. Adding a loop button should rarely require editing the waveform code.

The same boundaries help with drawing. GLX can retain graphics independently. During playback the playhead moves across the waveform. The sample data and zoom level stay the same, so the display can reuse the waveform geometry as the playhead advances.

## 1. Establish what must survive the port

Before changing code, read the original processor constructor, parameter layout, preparation, block processing, bypass path, state callbacks, editor constructor and listeners. Check the build files for JUCE modules and external libraries. A few lines of `juce::dsp` can stand for most of the signal processing.

Record which dependencies the target project can use. The Reflex examples in this guide assume the standard SDK. If the project must also be JUCE-free, identify the DSP algorithms that need a replacement early. Estimate that work separately from moving the application model and editor.

Make a small inventory for the specific product.

| Record | Include |
|---|---|
| Host contract | Plugin kind, formats, identifiers, bus layouts, MIDI direction, latency, tail, bypass and supported rates |
| Parameter contract | Stable ID, index, display name, choice order, units, default, range, interval, skew, text conversion and which computation uses it |
| Session | Additional ValueTree properties, defaults, versioning, file references, preset scope, window preferences and undo boundaries |
| Audio | Processing order, channel state, smoothing, resets, timed events and behaviour on another prepare |
| Interaction | What each control changes, gestures, modifiers, double clicks, resize rules, transient modes and displays |

**Decide compatibility explicitly.** A new test plugin can use its own identity and native sessions. Replacing a released plugin in existing DAW projects additionally requires compatible format IDs, parameter numbering and mappings, and a reader for old state. Preserve reference sessions and automation curves before promising that. Keep a test build's identity distinct so both versions can be compared in one host.

When possible, capture a few reference observations from the original. Choose inputs that expose the behaviour you need to preserve. Try a sustained note through a synth's release stage, for example, or a level change across a compressor's threshold. Record actual parameter values as well as labels. Defaults and rounding in the running product can differ from a literal in the source.

## 2. Start with the native shell

Create a plugin project with your own vendor, product and output directory.

```text
reflex create --template cpp_audioplugin --vendor Example --product StudyPlugin --output StudyPlugin
reflex generate --path StudyPlugin/project.cfg
```

The second command regenerates projects after configuration changes. The CLI defaults to platforms compatible with the host. Read the generated project's AGENTS.md and its actual declarations. Use `reflex doc list <query> --root cpp` to find symbols. For Bootstrap, the headers under `include/reflex_ext/bootstrap` and implementations under `src/reflex_ext/bootstrap` are especially useful.

| Generated file | Where the JUCE responsibilities move |
|---|---|
| `project.cfg` | Targets, sources, package identifier and AU codes. Register new translation units here and regenerate. |
| `code/entry.cpp` | Publication of the view and startup through Bootstrap. Keep the template's module startup, teardown and debug handling. |
| `code/instance.h`, `instance.cpp` | Processor, class description, parameter definitions, custom state, preparation and real-time work |
| `code/view.h`, `view.cpp` | Editor creation, child objects, layout, gestures, presentation and view state |
| `resources.xml`, `resources/styles.glx` | Embedded assets, fonts, styles and visual states. Edit the inputs. The resource build generates the C++ files. |

Check `Instance::MakeClasses` together with `project.cfg`. Set the class type, category, `num_params`, `channels_io`, `midi_io` and format IDs deliberately. The template includes an oscillator even when the class is an effect. Replace its generation and channel-copy logic with input processing. Align AU metadata with the class where applicable. Keep the resource subdomain consistent across the XML, startup key and `:res:Product/...` paths.

A useful first milestone is an effect with pass-through audio, one working output control and session recall. This isolates bus, parameter and lifecycle mistakes before introducing filters or a custom editor.

## 3. Assign owners and lifetimes

| Lifetime | Examples | Rule |
|---|---|---|
| Per plugin instance | Parameter values, routing, performance modes, document data | Everything needed to operate headless is reachable here. Keep separate plugin instances independent. |
| Prepared audio engine | Sample rate, coefficients, delay elements, scratch space, analysis producer | Prepare resources for the current configuration. Only the processing side mutates running filter state. |
| Editor | Controls, hover, pointer capture, retained graphics, subscriptions | Build from current state on every open. Release subscriptions and complete outstanding gestures on close. |
| Persistent preferences or session | Window dimensions, display options, user data | Store values and choose their scope. Recreate views from those values. |

An editor can depend on its instance. The instance must survive the editor. Avoid putting GLX objects, menus, graphics or handles in a processor merely to represent an absent view. Some reference types use a module-owned null object even when empty. Construct them after their module starts and release them before it stops. This matters in scanners and headless hosts as much as during normal shutdown.

Use the template's embedded GLX children where their lifetime matches the view. For dynamically created framework objects, `New<T>()` yields an unretained object for an owner to adopt, and `Make<T>()` yields a retained reference. Store `Retained<T>` when you own the lifetime. `AlreadyRetained<T>` relies on an existing owner. `Ref<T>` and `ConstRef<T>` refer to non-object values. Array and string views borrow their storage. A callback capturing a view pointer needs a lifetime guarantee, particularly for a popup or asynchronous file chooser.

## 4. Replace the parameter connections

JUCE's AudioProcessorValueTreeState (APVTS) usually combines parameter registration, live values, attachments and some session data. Work through these responsibilities separately.

### Declare each parameter once

In `Instance::PopulateParameters`, fill the supplied array in a stable order using distinct `Key32` IDs. Match the count in `MakeClasses`. Use `Bootstrap::DefineContinuousParameter`, `DefineDiscreteParameter`, `DefineEnumParameter` and `DefineBoolParameter`. Keep display names free to change independently of IDs.

The template provides an `add_param` lambda. For a linear output gain, the following fragment uses group bit 6 and stores a linear multiplier. The formatter can present dB.

```cpp
static constexpr UInt8 kOutputGroup = MakeBit(6);

add_param("output", Bootstrap::DefineContinuousParameter(
    L"Output", 0.0f, 2.0f, 0.01f, 1.0f, kOutputGroup));
```

Read expanded values through `GetParameterValues()`. Use `.fvalue` for continuous values and `.ivalue` for integers, choices and booleans. Treat the returned view as read-only. Direct writes bypass change tracking. Defaults are established during reset, so avoid deriving audio state from constructor-time parameter storage.

**Parameter ID and host index have separate jobs.** Bootstrap stores keys with values and can remap a saved session by key. A format adapter can publish indices as host parameter IDs, as the current CLAP adapter does. Preserve ordering as well as keys for a released product.

### Draw the conversion in both directions

A pointer coordinate, a normalized host value, a stored parameter and a DSP quantity can all have different units. For the output above, host 0.5 means multiplier 1.0 and display 0 dB. Sending 1.0 to `Automate` requests the top of the range.

Standard continuous expansion in this SDK is linear. A JUCE `NormalisableRange` may use skew, inversion, custom conversion or snapping. For nonlinear controls, one practical choice is a 0…1 parameter with an explicit conversion to engineering units shared by DSP, text and graph code. Apply the inverse when editing in engineering units. Verify the formatter, text entry, step behaviour and host display independently. A custom display string alone does not implement inverse parsing or change the host curve.

### Worked conversion · a skewed frequency control

Frequalizer's frequency range runs from 20 to 20,000 Hz, with 1,000 Hz at the midpoint of the knob. Its graph spans ten octaves. Suppose a user drags a point to the middle of the graph. What value should the plugin send to the host?

| Step | Calculation | Result |
|---|---|---|
| Convert plot position to Hz | `20 × 2^(10 × 0.5)` | 640 Hz |
| Apply the range and interval | Clamp to 20…20,000 Hz and round to the nearest Hz | 640 Hz |
| Convert Hz to host units | `((640 − 20) / 19980)^skew` | About 0.45 |
| Read the value back for DSP | `20 + 19980 × normal^(1 / skew)`, then snap | 640 Hz |

Here `skew = log(0.5) / log((1000 − 20) / 19980)` for JUCE's ordinary asymmetric power curve. Sending the graph coordinate 0.5 directly would select 1,000 Hz and the handle would jump to the right. For a different product, inspect its actual range conversion functions.

Keep one pair of conversions for the parameter and a separate pair for the plot axes. If storing normalized values, encode the default too. Parse units before converting typed input so `1 kHz` and `1000 Hz` reach the same value. For a stepped range, snap relative to its lower bound. Keep unsnapped motion during a drag or wheel sequence so repeated small movements can eventually cross a step. Check the endpoints, midpoint, reset and first edit after recall. Some JUCE projects initialize the DSP with a value that lies between legal steps.

### Choose the path by who initiated the change

| Origin | Path | Result |
|---|---|---|
| User moving a control | On the main thread call `BeginAutomation(index)`, repeated `Automate(index, normalized)`, then `EndAutomation(index)` | Local value and a host gesture |
| Main-thread programmatic change outside a gesture | `UpdateParameterValue(index, normalized)` | Local change and scheduled parameter-values report |
| Incoming host change | Let Bootstrap receive it. Consume values, flags and events in processing. | DSP and views reflect the host change without feeding it back |
| Session recall | Use the session restore path | Values and custom state return without manufacturing user gestures |

Use the stock binding for a standard control. With the current factory API, inside the template view constructor where `instance` is an `Instance&`, the binding is

```cpp
GLX::AddInline(m_controls, Bootstrap::ParameterControl::Create(instance, idx));
```

Check `include/reflex_ext/bootstrap/audioplugin/ui/parameter_control.h`. Some templates still construct `New<Bootstrap::ParamControl>(instance, idx)`. When the header exposes a protected default constructor and static `Create`, use the factory. Its adapter already forwards gestures and reads values. Avoid adding a second gesture around it.

A custom XY control needs one gesture per edited parameter. On pointer down, hit-test the handle and remember which axes apply. Capture the pointer and begin those gestures. On drag, map each coordinate to its parameter's units, clamp to the valid range and automate the normalized host value. Finish each open gesture once on release, cancellation or teardown. A double-click toggle also needs a complete gesture.

## 5. Move processing onto the audio timeline

### Prepare for every configuration

`OnPrepareProcessing(max_buffersize, samplerate, num_inputs, num_outputs)` is the point to accept supported layouts, allocate buffers and initialise rate-dependent data. Return whether processing is supported. A host can prepare again with the same parameter values. Rebuild or explicitly invalidate coefficients and reset the required histories each time. A sample-rate change alone need not set a parameter bit.

`OnProcessRt` receives the actual sample count, group flags, input events, an output event array and separate channel views for input and output. Read the input channels and write every advertised output for this block. Preserve channel independence. A JUCE replacing context can hide these responsibilities. Keep allocations, logging, blocking locks, UI access and file I/O out of the processing loop. Check capacity when generating many output events.

### Turn listeners into work at the right rate

A listener such as `parameterChanged("band3.frequency", v)` often does several jobs. Split it by consumer.

| Consumer | When | Typical work |
|---|---|---|
| Audio engine | At block start for ordinary controls | Recompute affected coefficients or smoothing targets |
| Timed engine | At event offsets when required | Trigger a voice, release a note or change a target partway through a block |
| Editor | On the next model update or display clock | Refresh controls, rebuild a curve or consume meter data |
| Document | At an edit or save boundary | Record undo, persist extra state or update an edited indicator |

Parameter definitions accept an eight-bit group mask. Assign bits by computation. A six-band EQ can use bits 0…5 for the bands and bit 6 for output. All five controls for a band share its bit. A larger synth can group by oscillator, envelopes and effects. One parameter can affect several groups.

At block start, read `GetParameterValues()` and update the affected groups. Keep filter histories separate per channel, share coefficients where appropriate and retain the original smoothing policy. A flag means “revisit this computation”. It carries neither event count nor timing. Use an explicit handoff for custom state shared with the audio thread. A change notification alone does not make a mutable graph safe to read concurrently.

**Timing detail.** If the original processor splits blocks at automation offsets, preserve that behaviour using the original events. Bootstrap's parameter view can already contain the last value in the block. See **Processing callbacks** in `reflex doc info Reflex::Bootstrap::AudioPlugin --root cpp` for a worked example. Check which offsets the target format and host deliver.

For MIDI and transport, inspect `System::AudioPlugin::Event` and `EventBuffer` in `include/reflex/system/entry/audioplugin.h`. A MIDI event's `idx` is a port, an automation event's is a parameter. `bps` is beats per second. Check `clock` and `beatpos` availability, and define the fallback for a missing clock. Test a note spanning blocks, a loop boundary and transport stop. If a feature changes latency, account for both the audio delay and host reporting through `ReportProcessingDelay`.

### Decide how much DSP to bring across

Keep independent algorithms and replace dependencies on JUCE buffers, DSP wrappers, math helpers and coefficient factories deliberately. A filter with the same name may use a different Q, shelf slope, gain unit or normalization. Compare impulse responses and magnitudes before declaring equivalence. Share a pure coefficient calculation between audio and UI where useful. Give each side its own working state.

For a fixed EQ, the filter chain can live in the plugin instance. Treat the analyser as a separate dependency. Similarly, a synthesizer can keep its voice engine while replacing the code that displays voice activity.

## 6. Port the JUCE editor to GLX

**Resist the temptation to translate the editor one component and one rectangle at a time.** A literal port of `resized()` can match the original screenshot perfectly. Then a longer label appears, the layout system tries to accommodate it, and the next timer tick puts everything back at the old coordinates. Fixing each conflict with another size constraint gradually removes the very behaviour that makes GLX useful.

Before building the first component, review these SDK guides.

- `reflex doc info Reflex::GLX/Layout --root cpp` — Read about auto-fit, inline positioning and flex to decide which children determine the panel's size.
- `reflex doc info Reflex::GLX/Styling --root cpp` — Read **Common Properties** for spacing and how `size` and `max` interact.
- `reflex doc info Border --root glx` — When porting `paint()`, use the **GLX Layers** codebase (`glx`) to check which properties a layer accepts and their types. Replace `Border` with the layer you're using.
- `reflex doc info "Reflex::GLX/State and Updates" --root cpp` — Read **Updating a branch** and **Application state and Bootstrap** to decide which controls should refresh together and which live values to sample directly.

**Check the spacing order.** By default, `margin`, `padding` and layer `indent` use Reflex order. Two values mean horizontal, vertical (`8,2` gives 8 on each side and 2 above and below). Four mean left, top, right, bottom. For example, `Border(indent: 0,8,0,0)` moves only the top edge down to leave room for a caption. CSS order applies only with `#option margin_syntax css`.

### Read the original layout for intent

Read `resized()` and sketch the regions it creates. For each axis, ask which children set their own size, which share spare space and which must stay aligned. A constant equal to three button heights and two gaps tells you how the buttons are arranged. An intentional aspect ratio or a minimum touch target gives you a constraint to preserve.

Try the sketch at the smallest and largest supported sizes. In a sample editor, the toolbar might keep its natural height while the waveform fills the rest. In a synthesizer, two envelope editors might grow together. Decide what should shrink first when space runs out.

| When the JUCE editor does this | Start with this in GLX |
|---|---|
| Removes a header and footer from a rectangle | Set vertical flow. Add the header and footer inline and the body with `AddInlineFlex`. |
| Centres a control in a vertical stack | Use `kOrientationCenter` on that child for horizontal centring. `kFlowCenter` centres the whole inline group along its flow axis. |
| Places buttons at either end of a row | Use horizontal flow with a flexible spacer between two inline buttons. |
| Estimates a caption width from its character count | Let a `Text` layer measure the actual font and value. Use indent for space around the text. |
| Positions a badge over a panel or stacks canvases | Use `AddFloat` for a pinned overlay or `AddStretch` for a layer that fills the parent. |
| Maps a value to a handle position | Compute the coordinate inside the plot from its allocated size. Use the inverse mapping for input. |

### Build one representative component first

Pick a component that exercises the layout, styling and input decisions you'll need elsewhere. For example, build one labelled dial, connect it to a parameter and place it in its actual row. Try a host update and a user edit before repeating the pattern.

Give the component a `GLX::Object` subclass if it owns controls, event handling and `OnSetStyle`. Simple grouping rows can be ordinary embedded objects. Build the hierarchy once in the constructors. These fragments assume the named children are members of their respective parents.

```cpp
// One labelled control
GLX::SetFlow(*this, GLX::kFlowY);
GLX::AddInline(*this, m_caption, GLX::kOrientationCenter);
GLX::AddInline(*this, m_dial, GLX::kOrientationCenter);

// Parent row with equal-width columns
GLX::SetFlow(*this, GLX::kFlowX);
for (auto & control : m_controls)
{
    GLX::EnableAutoFit(control, false, true);
    GLX::AddInlineFlex(*this, control);
}
```

**Flex shares the remaining space.** If one control starts wider because its title is longer, adding the same amount to each control preserves the difference. Disabling horizontal auto-fit on the equal columns keeps their contents from setting different starting widths. Keep their horizontal size constraints and margins consistent. Vertical auto-fit still lets the row accommodate its contents. Give long titles an overflow policy and make sure the smallest supported window can hold the controls.

For a resizable editor, enable the template view's resizable argument. Let GLX lay out the children when the host changes the available area. Keep host size negotiation and remembering the preferred window size separate from arranging the contents. Polling the window dimensions in `OnClock` to run a second layout pass is a sign to revisit the hierarchy.

Before adding more controls, check one asymmetric inset on screen. Try a longer caption, a larger font and extra padding. Check that the row adapts and neighbouring controls stay usable. If these changes require editing the editor's C++ coordinates, revisit the sizing relationships now.

### Give each component its own part of the stylesheet

Nest styles along the same boundaries as the components. The editor passes `style["Controls"]` to the row. Its `OnSetStyle` passes `style["Control"]` to each labelled control. Each control only needs to know the local names `Caption` and `Dial`.

```text
Controls:
{
    bg_colour: 48,60,66;
    Control:
    {
        padding: 6;
        Caption:
        {
            fg: Text(font: Medium; indent: 4; colour: 240); //uses default binding value: &value
        };
        Dial:
        {
            size: 48;
            render: x4;
            bg: ColourCanvas();
        };
    };
};
```

This excerpt assumes a declared `Medium` font and a custom dial canvas. The corresponding part of the control's `OnSetStyle` would apply `m_caption.SetStyle(style["Caption"])` and `m_dial.SetStyle(style["Dial"])`. A style reload can repeat this step without recreating controls, attaching more listeners or resetting values.

Paint a continuous background once on the common container. Add a local fill where it has a visual job, such as masking the border behind a caption. Put borders on the objects they enclose so they follow layout automatically. Keep colours, line weights, spacing and control sizes in the style, including properties read by custom drawing code.

### Let the skin control custom drawing

When moving a colour out of JUCE's `paint()`, decide who supplies it. A skin can define a named colour and override it in derived styles or states. A live value can come from an object property. See **Named style properties** and **Dynamic Binding** in `Reflex::GLX/Styling`.

For a custom waveform, keep the zero line's position in the scale calculation and move its thickness and colour into the skin. See **Styling a custom drawing** in `reflex doc info Reflex::GLX/Styling/Canvas --root cpp` for the stylesheet and C++ callback.

### Reuse interaction behaviour and update locally

Start with `Bootstrap::ParameterControl` for a standard plugin binding. For a custom rotary appearance, inspect `examples/Widgets/code/widgets/rotary_slider.cpp` and `examples/Widgets/resources/rotary_slider.glx` together. They show how a `GLX::RotarySlider` exposes the sweep and indicator to styled layers and how to observe the edit transaction. A different appearance can often keep the existing drag and input behaviour. Check wheel input at the ends of skewed ranges and ensure small movements can accumulate across a quantization step.

When replacing a JUCE listener, decide which controls need immediate feedback. Move a dragged handle locally and let the next model update refresh dependent displays. In a JUCE-hosted view, arrange that refresh through the bridge. For Bootstrap, see **Updating a branch** and **Preserving an edit** in `Reflex::GLX/State and Updates`.

For custom gestures, see `Reflex::GLX/Events` and the pointer capture example in `examples/Custom Drawing/code/widget.cpp`.

### Separate drawing by what changes

When splitting up a JUCE `paint()` method, list the inputs to each drawing operation. For a synth envelope, changing the attack time alters the curve. A voice advancing through the envelope moves its indicator. Give the curve and indicator separate objects so GLX can reuse the curve geometry as the indicator moves.

Compare the `GraphicCanvas` in Graph Viewer with the `ColourCanvas` in Custom Drawing. Use `reflex doc info Reflex::GLX/Examples --root cpp` to find the paired C++ and stylesheet files.

### Choose where to render and oversample

JUCE's ImageCache reuses loaded images. GLX's `render` property gives a branch its own drawing surface. A moving playhead can force that entire surface to repaint even when GLX reuses the waveform geometry. If this is expensive, give the waveform its own oversampled surface and draw the playhead as a sibling overlay.

See **Rendering and anti-aliasing** in `Reflex::GLX/Styling` for density and grouping. Inspect the result at 1x as well as on a high-density display.

### Transfer live display data from the audio engine

If the original processor checks for an active editor before collecting analysis data, move that demand signal into instance-owned state. Closing the editor must leave processing valid even if a worker finishes later. See **Audio displays** in `reflex doc info "Reflex::GLX/Threads and Contexts" --root cpp` for meters, waveforms and ordered frames.

## 7. Save the product and restore it headlessly

Bootstrap already serializes parameter IDs and values in the plugin session. On recall it can remap keys and supply defaults for missing parameters. Preserve the meaning and unit of each key. Changing a stored Hz value to a normalized value requires migration even if its key survives.

| Data | Suggested home |
|---|---|
| Automatable parameters | Built-in parameter state |
| Pattern, tuning table, custom routing or other document data | Instance `OnReset`, `OnStore`, `OnRestore` |
| Session-specific view options | View `OnResetState`, `OnStoreState`, `OnRestoreState` or plain model fields if needed while closed |
| User-wide preferences | Application preferences |
| Hover, drag origin, FFT history, live filter delay elements | Transient state, normally recreated |

The template's instance and view have independent `kChunkVersion` constants. Zero disables the respective custom callbacks. Start at 1 when adding data. Set meaningful defaults, serialize and deserialize fields in the same order and plan for older versions. Validate incoming formats and lengths at the boundary. The standard string serializers have 16-bit lengths, including 65,535 encoded bytes for UTF-8 and 65,535 code units for UCS-2. Use a suitable larger format for long documents or assets.

Check the lifecycle of view data carefully. Bootstrap restores view state on attach and stores it on detach. A host can save while the editor is still open. If the current size must be saved immediately, make sure the latest value reaches the saved state in that sequence as well. Never require a window to restore the sound.

Distinguish the minimum usable layout size, the preferred size saved in the session and the size the host actually grants. A resize request can complete asynchronously. Reading the current bounds immediately after the request can overwrite the restored preference with the old size. Lay out against the available area and record the accepted size once the host has responded. Check reopening in a host that constrains the requested size.

For undo, decide what one user action should reverse. An XY drag may produce two host gestures and hundreds of updates but one document edit. See `reflex doc info Reflex::Data::History --root cpp` for recording that edit and budgeting archive space.

## 8. Worked example · Frequalizer

This optional case study follows a band edit from the host parameter to the audio engine and back to the display. For a checklist you can use with any plugin, skip to [verification](#9-verify-the-port-in-stages).

Read the [processor](https://github.com/ffAudio/Frequalizer/blob/master/Source/FrequalizerProcessor.cpp), [editor](https://github.com/ffAudio/Frequalizer/blob/master/Source/FrequalizerEditor.cpp) and [analyser](https://github.com/ffAudio/Frequalizer/blob/master/Source/Analyser.h) together. Pin the source revision for your comparison. These are useful observations from the reviewed version.

### Parameters and interaction

- **Inventory.** Output comes first, then six bands with type, frequency, Q, gain and active in that order. That makes 31 parameters. The initial types are high-pass, low shelf, peak, peak, high shelf and low-pass, at 20, 250, 500, 1,000, 5,000 and 12,000 Hz respectively. Preserve the full choice list, including no filter, first-order variants, all-pass, notch and band-pass. A six-band demonstration with only peak filters would exercise a much smaller part of the original.
- **Mapping.** The graph spans ten octaves with `Hz = 20 × 2^(10x)`. Halfway across is 640 Hz. The JUCE frequency parameter's skew instead puts 1,000 Hz at normalized 0.5. The graph's right edge reaches 20,480 Hz while the parameter ends at 20,000 Hz. Convert through Hz and clamp. Inspect the Q and gain ranges and their intervals too. Gain is displayed in dB and used as a linear multiplier.
- **Gesture.** Pick a peak band and drag it to 1 kHz at unity gain. The handle is about 56.44% across the plot. With the original host curve the frequency sent to the host is 0.5. The band group becomes dirty. At the next appropriate audio boundary update that band's coefficients. The knob, value label and plot all read the resulting setting. Repeat with host automation and verify no outgoing gesture. Also check frequency-only drags, double-click active toggles and the filter-type context menu.
- **Solo.** The source keeps a separate solo index. While soloing, only the selected band processes. Clearing solo restores the active mask, including bands previously disabled. Keep solo in the instance with an appropriate audio handoff. Preserve the active parameters throughout. The original session writer does not explicitly persist solo.
- **Session.** The JUCE processor writes its ValueTree plus editor dimensions. Decide whether the trial requires importing those bytes or simply reproducing recall in the new format. Check both the editor-open and editor-closed save paths.

### Arrange the editor

One GLX layout for this port gives the plot spare height and lets the controls determine their own height.

```text
Editor                                     vertical flow
  Plot                                     takes spare height
    Grid, spectrum, response, handles       share the plot bounds
  Controls                                 horizontal flow, content-sized height
    Band strip × 6                         equal widths
      Caption, selector                    sized from text and style
      Q and gain                           share a row
      Solo and active                      sit at opposite ends of a row
      Frequency and readout                centred below
    Output                                 same column width, different contents
  Footer                                   artwork and links at their natural height
```

Apply the equal-width pattern from section 6 to all seven columns, including output. Pass `style["Band"]` to each band strip and give the output strip its own substyle. Inside a band strip, a flexible spacer keeps solo and active at opposite edges as their labels change.

```cpp
// Band strip
GLX::SetFlow(*this, GLX::kFlowY);
GLX::AddInline(*this, m_caption, GLX::kOrientationCenter);
GLX::AddInline(*this, m_selector);
GLX::AddInline(*this, m_knob_row);
GLX::AddInline(*this, m_buttons);
GLX::AddInline(*this, m_frequency, GLX::kOrientationCenter);

GLX::SetFlow(m_buttons, GLX::kFlowX);
GLX::AddInline(m_buttons, m_solo, GLX::kOrientationCenter);
GLX::AddInlineFlex(m_buttons, m_spacer);
GLX::AddInline(m_buttons, m_active, GLX::kOrientationCenter);
```

### Cache responses and transfer spectra

| Layer | Source | Refresh when |
|---|---|---|
| Grid and labels | Style, bounds, pixel size and axis mapping | Any of these changes |
| Individual response | Band settings and sample rate | That band's coefficients or the frequency sampling points change |
| Combined response | Cached band magnitudes, active/solo mask and output gain | A contributing response or mix setting changes |
| Handles and hover | Control values, geometry and pointer state | The handle moves or its appearance changes |
| Input/output spectra | Samples observed before and after processing | A new usable analysis frame arrives |

GLX can reuse prepared geometry between draws. Keep the grid out of the live spectrum callback. Reuse band magnitudes when only the output gain changes. Moving the pointer across a handle should change its highlighting without evaluating six filters across the full frequency range again.

The source takes input and output taps around the chain when an editor exists. Preserve the location of those taps and the visual result. Route demand and frames through instance-owned data. One option is to queue sample frames for a worker to run the FFT and publish completed spectra through a second queue. If replacing the JUCE FFT, record the transform size, window normalization, overlap, channel summing and averaging. A scaling difference can shift the spectrum by several dB even when the filter response is correct.

Check each filter type in isolation. Compare the displayed response against actual audio with solo, bypass and non-unity output. Hover a handle while analysis runs and check that incoming frames leave the grid and response caches intact.

## 9. Verify the port in stages

Run builds and tests under the permissions and conventions of the working project. For an automated Reflex debug app run, use `--terminate-on-assert` and optionally `--auto-quit <seconds>`. Check `reflex_log.txt` and `reflex_leaks.txt`. A standalone window exercises only part of a plugin's lifecycle.

| Exercise | Evidence of success |
|---|---|
| Scan, instantiate, restore and process with no editor | Correct output and parameter values with no UI dependency |
| Prepare twice, change sample rate and block length, exercise supported channel layouts | Correct output after reprepare, no stale samples or unintended channel bleed |
| Replay the same inputs and parameter changes in both versions, using audio, timed notes or transport events as appropriate | Output matches within documented tolerances for timing, levels and smoothing. Record intentional deviations. |
| Edit a parameter through each available control, then automate it from the host | Consistent units, matched displays, balanced gestures and no automation echo |
| Increase font size and padding, lengthen one caption and reload the style | Layout preserves intended alignment and controls stay clickable without C++ positioning changes |
| Resize to the minimum, then enlarge the editor while values change | Flexible regions absorb the change, text follows the chosen overflow policy and readouts don't shift neighbouring controls |
| Inspect custom drawing at 1× and high pixel density | Fine lines and curves remain smooth and text stays legible |
| Hover or focus a control while values or live displays update | Feedback appears promptly without triggering unrelated layout, geometry or analysis work |
| Close mid-drag, reopen while processing, repeatedly resize | No unfinished gesture, stale view, duplicate subscription or dropped audio |
| Save while open, save while closed, restore into a fresh instance | Equivalent persistent settings and sound, correct window policy and edited indication |
| Run two instances, close one, then change the other | Independent state and display updates, clean teardown |
| Exercise each required plugin format in a host | Correct identity, buses, host automation, session recall and latency. Record any untested combinations. |

When reporting a discrepancy, include the source behaviour, the expected result, the smallest reproducing sequence, the SDK revision and the tested target. Distinguish a product decision, an unimplemented part of the port, a missing explanation and an SDK defect. That distinction is particularly useful during a first migration.

## Source map for further reading

**In the Reflex SDK** — Start with `templates/cpp_audioplugin/code/`. Check `include/reflex_ext/bootstrap/audioplugin/` for the public surface, `src/reflex_ext/bootstrap/audioplugin/` for parameter conversion, processing and control adapters, and `src/reflex_ext/bootstrap/common/bootstrap_ui_view.cpp` for view monitoring. See `include/reflex/core/queue.h`, `include/reflex/data/serialization/string.h` and `src/reflex/data/interfaces/history.cpp` for queues, string limits and undo. The Custom Drawing and Graph Viewer examples cover input and retained drawing.

**Finding existing UI behaviour** — Search by interaction as well as appearance. For example, inspect `examples/Widgets/code/widgets/rotary_slider.cpp` alongside `examples/Widgets/resources/rotary_slider.glx` for an editable dial. For a plot, compare `examples/Custom Drawing` with `examples/Graph Viewer`. Follow the example from its C++ object to the corresponding style layer before deciding which pieces need custom code.

**Other JUCE examples** — [ChowKick](https://github.com/Chowdhury-DSP/ChowKick/blob/main/src/dsp/Trigger.cpp) illustrates timed instrument triggers. [simple-arp](https://github.com/willardjansen/simple-arp/blob/master/Tests/ArpTest.cpp) provides loop and transport scenarios. [BYOD](https://github.com/Chowdhury-DSP/BYOD/blob/main/src/processors/chain/ProcessorChainActions.cpp) demonstrates reversible routing edits. [JUCE's sampler](https://github.com/juce-framework/JUCE/blob/master/examples/Plugins/SamplerPluginDemo.h#L2212-L2267) illustrates explicit transfer of prepared resources across threads. [pluginval](https://github.com/Tracktion/pluginval/blob/develop/source/tests/BasicTests.cpp) supplies useful lifecycle scenarios.

## Appendix 1. Common JUCE components and features

Start with the interaction you want to preserve. A JUCE slider with a text box may become two controls sharing one parameter. A caption and an icon may become two layers on an existing button. Give a part its own object when it needs independent layout, input or updates.

### Controls and text

| JUCE | Reflex approach |
|---|---|
| `Component` | Use `GLX::Object` for a group or a styled surface. Derive a class when it owns behaviour, child controls or local style application. |
| `Label` | Draw a `Text` layer on the existing object, or use `GLX::Label` for a separate layout item. `GLX::SetText` and the layer share the default `value` property. |
| Editable `Label`, `TextEditor` | Use `GLX::TextArea` for single-line input. Pass `true` to its constructor for multiline editing. See [TextArea](../examples/Widgets/code/widgets/textarea.cpp). |
| `TextButton`, `ToggleButton` | Use `GLX::Button` and `GLX::BindClick`. For a toggle, change the model on click and reflect its value with `GLX::Select` and `@State selected`. See [Button](../examples/Widgets/code/widgets/button.cpp). |
| `DrawableButton`, `ShapeButton` | Style the button with image or vector layers. Use states for hover, pressed and selected artwork. |
| Rotary or linear `Slider` | Use `GLX::RotarySlider` with `AttachRotaryDisplayPropertiesDelegate` for a dial or `AttachSliderDisplayPropertiesDelegate` for a linear display. Compare the four controls in the [C++ example](../examples/Widgets/code/widgets/rotary_slider.cpp) and [stylesheet](../examples/Widgets/resources/rotary_slider.glx). |
| `Slider` with an editable value | Pair the control with a single-line `GLX::TextArea`. Share the parameter definition's `ToString` and `FromString` so the readout and the dial agree on units. |
| `AudioProcessorValueTreeState` attachments | Start with `Bootstrap::ParameterControl::Create(instance, index)`. For a custom control, follow the [parameter and gesture paths](#4-replace-the-parameter-connections). |

For numeric entry, listen for `GLX::kTransaction` from the text area's content child. Commit a changed value once at `kTransactionStageEnd` and restore the current model value on cancellation. Focus loss can end an edit without an Enter keypress. Compare the text with what the user started editing so an untouched field cannot overwrite newer host automation. See the [Notes editor](../examples/Notes/code/view.cpp) for a transaction-end handler.

### Choices, menus and help

| JUCE | Reflex approach |
|---|---|
| `ComboBox` | Use `GLX::Popup` for an anchored choice menu. Populate it on open with `GLX::GetMenu(e)` and `GLX::AddMenuOption`. Refresh the caption from the selected model value. See [Popup](../examples/Widgets/code/widgets/popup.cpp). |
| `PopupMenu` | Use `GLX::OpenContextMenu(source)` at the pointer. Add commands directly or let parents contribute rows as the open event propagates. See [Menu](../examples/Widgets/code/widgets/menu.cpp). |
| `TooltipWindow`, `TooltipClient` | Attach hint text to an object under a dedicated property ID. A shared hover listener can look up the nearest hint and display it after a delay. |
| `BubbleMessageComponent` | Show a styled foreground object anchored to the control. Dismiss it on a clock or in response to input. |
| `FileChooser` | Use `GLX::ShowFileDialog` for open and save dialogs. See [Notes](../examples/Notes/code/view.cpp). |

**Match each menu row to its substyle.** By default, `AddMenuOption` uses `option`, `AddItem(label)` uses `item`, and `AddSubMenu(label)` uses `folder`. Compare the [shared menu style](../examples/Widgets/resources/common.glx) with the calling code. `BindMenuSelect` counts every row, including headings and separators. Use per-row click handlers when row positions differ from model IDs.

For pointer tooltips, listen for `GLX::Core::Desktop::kNotificationMouseOver`. Walk up from the hovered object so a child can inherit its parent's hint. Cancel the pending display when the target changes. Place the hint in the source window's foreground, keep it inside the window and disable mouse input on the hint so it cannot steal hover. The [Drag and Drop example](../examples/Drag%20and%20Drop/code/view.cpp) shows the same foreground technique for a custom cursor.

### Layout, drawing and updates

| JUCE | Reflex approach |
|---|---|
| `GroupComponent` | Style a container with a border and caption. Use `AddFloat` to pin a separate caption over the border. |
| `TabbedComponent` | Use `GLX::TabGroup` to switch panels. See the [Widgets view](../examples/Widgets/code/view.cpp). |
| `Viewport`, `ScrollBar` | Put scrolling content in `GLX::ScrollArea`. For a long list, consider `GLX::VirtualList` so only visible rows need controls. See [Table Editor](../examples/Table%20Editor/code/view.cpp). |
| `resized()`, `setBounds()` | Express the sizing relationships with flow, auto-fit, inline and flex. Reserve calculated coordinates for positions with a meaning in the display, such as a playhead. See [editor layout](#read-the-original-layout-for-intent). |
| `LookAndFeel` | Share styles through inheritance and aliases. Use nested substyles and states for local variations. |
| `paint()`, `paintOverChildren()` | Use `bg` and `fg` layers respectively. For custom geometry, see [Custom Drawing](../examples/Custom%20Drawing/code/widget.cpp) and [oversampling](#choose-where-to-render-and-oversample). |
| `repaint()`, `Timer` | Use `Redraw()` for changed graphics and `Update()` to schedule `OnUpdate()`. Use a clock for time-dependent work such as reading a live meter. |
