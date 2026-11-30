/*
 * DialogParts.h
 *
 * The parts of a dialog step that the dialog surface (DialogHost.h) shows on its card rather than in its content,
 * each written in the content as one of its children: <ds_dialog_footer>, the step's own buttons, kept at the bottom of
 * the card, below the content, which scrolls on its own. While the step shows, each is moved to its place on the card;
 * it goes back to where it was written in the content when the step does. Actions raised in them still go to the view
 * the content is written in.
 *
 *     <ds_dialog name="save_dialog" ...>
 *         …the content…
 *         <ds_dialog_footer>
 *             <ds_button name="cancel" .../>
 *             <ds_button name="ok" ...><style name="action_btn"/></ds_button>
 *         </ds_dialog_footer>
 *     </ds_dialog>
 */

#pragma once

#include "helix_xml.h"

namespace UI::Xml::DialogParts
{
	/** A part of a step shown on the card */
	enum class Part
	{
		footer, // <ds_dialog_footer>: its buttons, under the content
	};

	/** Register the parts' elements with the XML engine */
	void registerXml();

	/** The part `part` written in `content` (one of its children), or nullptr */
	lv_obj_t* in(lv_obj_t* content, Part part);
} // namespace UI::Xml::DialogParts
