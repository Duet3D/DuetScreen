/*
 * DialogParts.h
 *
 * The parts of a dialog step that the dialog surface (DialogHost.h) shows on its card rather than in its content,
 * each written in the content as one of its children: <ds_dialog_header>, what the step has to say or do about all of
 * it, in the card's header between its title and the close button; and <ds_dialog_footer>, the step's own buttons,
 * kept at the bottom of the card, below the content, which scrolls on its own. While the step shows, each is moved to
 * its place on the card; it goes back to where it was written in the content when the step does. Actions raised in them
 * still go to the view the content is written in.
 *
 *     <ds_dialog name="save_dialog" ...>
 *         <ds_dialog_header>
 *             <lv_label name="state" .../>
 *         </ds_dialog_header>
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
		header, // <ds_dialog_header>: in the header, beside the title
		footer, // <ds_dialog_footer>: its buttons, under the content
	};

	/** Register the parts' elements with the XML engine */
	void registerXml();

	/**
	 * The part `part` written in `content` (one of its children, or shown on the card), or nullptr; the first written,
	 * if it has more than one
	 */
	lv_obj_t* in(lv_obj_t* content, Part part);
} // namespace UI::Xml::DialogParts
