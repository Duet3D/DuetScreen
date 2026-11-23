/*
 * SizeScope.h
 *
 * The `size.*` names: the shape of a view, so XML can turn what it shows to suit: `size.portrait` is 1 while the view
 * is taller than it is wide. Every XmlView has one, measuring its own root: a page's is the area pages are shown in,
 * a placed widget's its place, a dialog's the dialog. A component used as an element of a view (a list's row) has its
 * view's.
 *
 *     <!-- A bar runs along the gauge's long side -->
 *     <bind_style_if name="bar_upright" cond="size.portrait"/>
 *
 * Shape only: whether something fits is <ds_fit>'s to say (Widgets/Layout/DsFit.h), by trying it, so XML never
 * compares sizes with numbers that a font, a UI size or a translation would leave out of date.
 *
 * A view that uses this must be sized by where it is (`100%`, `flex_grow`, a grid cell, a free layout's box), never by
 * its own content: turning what it shows would change its shape, which would turn what it shows, and so on.
 * The UI lint reports a view whose root is `content` wide or tall and uses it.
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
		IntSubject m_portrait;		   // `portrait`: 1 if the box is taller than it is wide, else 0
	};
} // namespace UI::Xml
