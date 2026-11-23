/*
 * UiSize.cpp
 */

#include "UiSize.h"
#include "Debug.h"
#include "Storage.h"
#include "UI/Xml/Runtime/XmlUi.h"
#include "helix_xml.h"
#include "src/xml/lv_xml_base_types.h"
#include "utils/StorageHelper.h"
#include <algorithm>

namespace UI::UiSize
{
	namespace
	{
		/** The index in SIZES of the size called `id`, or nullopt if there is none */
		std::optional<size_t> indexOf(std::string_view id)
		{
			const auto it = std::find_if(SIZES.begin(), SIZES.end(), [id](const Size& size) { return size.id == id; });
			return it == SIZES.end() ? std::nullopt : std::optional(static_cast<size_t>(it - SIZES.begin()));
		}

		/** Draw everything read from now on at `size` */
		void use(const Size& size)
		{
			lv_xml_set_length_scale(size.percent);
		}

		/** Build the UI again at the size in use; an lv_async_call() callback */
		void reloadCb(void*)
		{
			Xml::reload();
		}
	} // namespace

	const Size& current()
	{
		return SIZES[currentIndex()];
	}

	size_t currentIndex()
	{
		return indexOf(StorageHelper::getData(ID_UI_SIZE)).value_or(0);
	}

	void apply()
	{
		const std::string_view stored = StorageHelper::getData(ID_UI_SIZE);
		if (!indexOf(stored))
		{
			LOG_WARN("UI size \"{:s}\" isn't one there is: drawing at {:s}", stored, SIZES[0].id);
		}
		use(current());
	}

	bool set(std::string_view id)
	{
		const auto index = indexOf(id);
		if (!index)
		{
			LOG_WARN("UI size \"{:s}\" isn't one there is", id);
			return false;
		}
		if (*index == currentIndex() && lv_xml_get_length_scale() == SIZES[*index].percent)
		{
			return true;
		}
		StorageHelper::setData(ID_UI_SIZE, SIZES[*index].id);
		use(SIZES[*index]);
		lv_async_call_cancel(reloadCb, nullptr);
		lv_async_call(reloadCb, nullptr);
		return true;
	}

	int32_t px(int32_t standard)
	{
		return lv_xml_scale_length(standard);
	}

	int32_t toStandard(int32_t pixels)
	{
		const int64_t percent = lv_xml_get_length_scale();
		const int64_t scaled = static_cast<int64_t>(pixels) * 100;
		// Round half away from 0, as px() does
		return static_cast<int32_t>(scaled >= 0 ? (scaled + percent / 2) / percent
												: -((-scaled + percent / 2) / percent));
	}
} // namespace UI::UiSize
