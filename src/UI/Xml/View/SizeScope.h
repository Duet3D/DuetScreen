/*
 * SizeScope.h
 *
 * The `size.*` names: how big a view is, so XML can fit what it shows to its size. Every XmlView has one, measuring
 * its own root: a page's is the area pages are shown in, a placed widget's its place, a dialog's the dialog.
 *
 *     <!-- The standby target goes when the row is too narrow for it -->
 *     <ds_button name="standby" bind_text="row.standby">
 *         <bind_flag_if cond="size.width lt 300" flag="hidden"/>
 *     </ds_button>
 *     <!-- The side column goes under the jog buttons on a narrow page -->
 *     <lv_obj name="columns">
 *         <style name="columns_side_by_side"/>
 *         <bind_style_if name="columns_stacked" cond="size.width lt 760"/>
 *     </lv_obj>
 *
 * A component used as an element of a view (a list's row, a settings row) has its view's size.
 *
 * `size.width` and `size.height` are pixels at the Standard size (see UI/Styles/UiSize.h), like every length written
 * in XML, so a number compared with them means the same at every UI size: at a larger size the same screen has fewer
 * of them, and the UI shows less. Each component chooses its own thresholds, for what it shows, where it uses them;
 * say why in a comment.
 *
 * Lay a view out with `%`, `fr` and `flex_grow` first: it must look right at its default and smallest sizes without
 * these. Use them to hide secondary parts, to step a value's font, for orientation and to move parts around (stack
 * columns, put tabs over a page), with `bind_flag_if` and `bind_style_if` (never `<if>`, which builds its contents
 * again at every change).
 *
 * A view that uses these must be sized by where it is (`100%`, `flex_grow`, a grid cell, a free layout's box), never by
 * its own content: what it shows for its size would change its size, which would change what it shows, and so on.
 * The UI lint reports a view whose root is `content` wide or tall and uses the size along it.
 *
 * The names are declared in fields(), and listed in the UI API reference (docs/XML_UI_API.md).
 */

#pragma once

#include "UI/Xml/Binding/Fields.h"
#include "UI/Xml/Binding/Scope.h"
#include "UI/Xml/Binding/Subjects.h"
#include "helix_xml.h"

namespace UI::Xml
{
	class SizeScope : public FieldProvider
	{
	  public:
		/** A scope of `size.*` names, all 0 until it follows a box. It is followed only by the globals. */
		SizeScope();

		/** Stop following the box; the subjects go, which unbinds every widget still bound to them */
		~SizeScope() override;

		SizeScope(const SizeScope&) = delete;
		SizeScope& operator=(const SizeScope&) = delete;

		/** Declare the names (without their prefix, `size.`) */
		void fields(FieldVisitor& f) override;

		/** Measure `box`, a view's root, and follow its size until it is deleted or this scope goes, whichever is first */
		void follow(lv_obj_t* box);

		/** The scope, to be the parent of the view's own (see XmlView) */
		const Scope& getScope() const { return m_scope; }

	  private:
		/** The box's size changed: measure it again */
		static void sizeChangedCb(lv_event_t* e);

		/** The box is being deleted: stop measuring it */
		static void boxDeletedCb(lv_event_t* e);

		/** Stop following the box, if there is one */
		void unfollow();

		/** Publish the box's size */
		void measure();

		Scope m_scope;				   // Holds the subjects below
		lv_obj_t* m_box = nullptr;	   // The box measured; nullptr before follow() and once it is deleted
		IntSubject m_width;			   // `width`, Standard pixels
		IntSubject m_height;		   // `height`, Standard pixels
		IntSubject m_portrait;		   // `portrait`: 1 if the box is taller than it is wide, else 0
	};
} // namespace UI::Xml
