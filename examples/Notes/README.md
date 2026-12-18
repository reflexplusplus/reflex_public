# Notes

Create a collection of notes, switch between them and save them together
in one document.

The view pairs a `GLX::List` with a multiline `GLX::TextArea` in a resizable
`GLX::Split`. It uses editing transactions to send changes to the application
model and a context menu to delete notes.
