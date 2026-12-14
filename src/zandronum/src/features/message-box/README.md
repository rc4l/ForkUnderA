# message-box

The pointer on a Yes/No prompt (quicksave overwrite, end game, quit, open a link).

- Over Yes or No the pointer highlights it, and a click released there answers with it, as before.
- Off the options the highlight stays where it was, and a click released there answers nothing. ZDoom and UZDoom clear the highlight there, so Enter then answers No, and a click anywhere else answers No.
- This matters when the pointer is grabbed and hidden: the engine puts it back at the screen's centre, which lies in the prompt's message, and that move used to clear the highlight so Enter quietly answered No.

## Files

- `computation/messagebox_compute`: `ComputeMessageBoxOption` (the option under a screen point) and `ComputeMessageBoxPointer` (the highlight and answer after a pointer event), tested.

## In-engine hooks

- `menu/messagebox.cpp` `DMessageBoxMenu::MouseEvent`: asks both for every pointer event on a Yes/No prompt, and answers through `MenuEvent(MKEY_Enter)` as before.
