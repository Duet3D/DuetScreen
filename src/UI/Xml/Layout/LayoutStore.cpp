/*
 * LayoutStore.cpp
 */

#include "LayoutStore.h"
#include "Debug.h"
#include "UI/Xml/Runtime/XmlUi.h"
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <map>
#include <sstream>
#include <unistd.h>

namespace UI::Xml::Layouts
{
	namespace
	{
		/** The layouts of one slot for one shape of screen */
		struct Variant
		{
			std::optional<Layout> fallback; // The default: the last bundle's layout but the user's own
			std::optional<Layout> saved;	// The user's own, or the default
			std::optional<Layout> shown;	// What is shown: the saved layout, or one being previewed

			/** Whether there is a layout for this shape of screen, saved or being previewed */
			bool exists() const { return shown.has_value(); }
		};

		/** The layouts of one slot */
		struct SlotLayouts
		{
			std::optional<Layout> locks; // The built-in layout, giving the locked items
			Variant landscape;			 // For a landscape screen, and a portrait one when there is no portrait
			Variant portrait;			 // For a portrait screen, if the slot has one

			/** The variant for `orientation`: the landscape one if there is no other */
			Variant& at(Orientation orientation)
			{
				return orientation == Orientation::Portrait && portrait.exists() ? portrait : landscape;
			}

			/** The variant for `orientation` itself, which save() and preview() fill if the slot has none yet */
			Variant& exactly(Orientation orientation)
			{
				return orientation == Orientation::Portrait ? portrait : landscape;
			}
		};

		std::map<std::string, SlotLayouts, std::less<>> s_slots; // Every slot's layouts, by slot
		std::filesystem::path s_localDir;						 // Where save() writes
		std::vector<LayoutListener*> s_listeners;				 // Told about changes
		Orientation s_orientation = Orientation::Landscape;		 // The screen's shape: which variant is shown

		/** The variant of `slot` the screen shows, or nullptr if the slot has no layout */
		Variant* current(std::string_view slot)
		{
			const auto it = s_slots.find(slot);
			return it == s_slots.end() ? nullptr : &it->second.at(s_orientation);
		}

		/** The local bundle's file for `layout`: `<slot>.json`, or `<slot>.portrait.json` for a portrait one */
		std::filesystem::path localFile(const Layout& layout)
		{
			const std::string_view suffix = layout.orientation == Orientation::Portrait ? ".portrait" : "";
			return s_localDir / "layouts" / fmt::format("{:s}{:s}.json", layout.slot, suffix);
		}

		/** Tell every listener `slot` has changed */
		void notify(std::string_view slot)
		{
			// A listener may remove itself (its widget deleted) while being told
			const std::vector<LayoutListener*> listeners = s_listeners;
			for (LayoutListener* listener : listeners)
			{
				if (std::find(s_listeners.begin(), s_listeners.end(), listener) != s_listeners.end())
				{
					listener->onLayoutChanged(slot);
				}
			}
		}

		/** Repair `layout` with `locks`, reporting each change against `file` */
		void repairInto(Layout& layout,
						const Layout* locks,
						const std::filesystem::path& file,
						std::vector<LoadIssue>& issues)
		{
			for (auto& change : repair(layout, locks))
			{
				LOG_WARN("UI layout {:s}: {:s}", file.string(), change);
				issues.push_back({file, std::move(change)});
			}
		}

		/** Write all of `text` to `path` and flush it to the card */
		bool writeAndSync(const std::filesystem::path& path, std::string_view text, std::string& error)
		{
			const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
			if (fd < 0)
			{
				error = fmt::format("can't write {:s}: {:s}", path.string(), std::strerror(errno));
				return false;
			}
			size_t written = 0;
			while (written < text.size())
			{
				const ssize_t n = ::write(fd, text.data() + written, text.size() - written);
				if (n < 0)
				{
					if (errno == EINTR)
					{
						continue;
					}
					error = fmt::format("can't write {:s}: {:s}", path.string(), std::strerror(errno));
					::close(fd);
					return false;
				}
				written += static_cast<size_t>(n);
			}
			const bool synced = ::fsync(fd) == 0;
			if (::close(fd) != 0 || !synced)
			{
				error = fmt::format("can't save {:s}: {:s}", path.string(), std::strerror(errno));
				return false;
			}
			return true;
		}

		/** Flush the directory `dir`'s entries (a rename in it) to the card */
		void syncDirectory(const std::filesystem::path& dir)
		{
			const int fd = ::open(dir.c_str(), O_RDONLY | O_DIRECTORY);
			if (fd >= 0)
			{
				::fsync(fd);
				::close(fd);
			}
		}

		/**
		 * Create `dir` and any folders above it that are missing, and flush each new folder's entry to the card: a
		 * file synced into a folder whose own entry was never written is lost with the folder at a power cut
		 * @param error Set to what went wrong if false is returned
		 */
		bool makeDirectories(const std::filesystem::path& dir, std::string& error)
		{
			std::error_code ec;
			std::vector<std::filesystem::path> missing; // Deepest first
			for (std::filesystem::path p = dir; !p.empty() && !std::filesystem::exists(p, ec); p = p.parent_path())
			{
				missing.push_back(p);
				if (p == p.parent_path())
				{
					break;
				}
			}
			std::filesystem::create_directories(dir, ec);
			if (ec)
			{
				error = fmt::format("can't create {:s}: {:s}", dir.string(), ec.message());
				return false;
			}
			for (auto it = missing.rbegin(); it != missing.rend(); ++it)
			{
				syncDirectory(it->parent_path().empty() ? std::filesystem::path(".") : it->parent_path());
			}
			return true;
		}

		/** Write `text` to a temporary file beside `file`, then rename it over `file` */
		bool replace(const std::filesystem::path& file, std::string_view text, std::string& error)
		{
			std::filesystem::path temporary = file;
			temporary += ".tmp";
			if (!writeAndSync(temporary, text, error))
			{
				return false;
			}
			std::error_code ec;
			std::filesystem::rename(temporary, file, ec);
			if (ec)
			{
				error = fmt::format("can't replace {:s}: {:s}", file.string(), ec.message());
				return false;
			}
			syncDirectory(file.parent_path());
			return true;
		}

		/** The contents of `path`, or nullopt if it can't be read */
		std::optional<std::string> readFile(const std::filesystem::path& path)
		{
			std::ifstream file(path, std::ios::binary);
			if (!file)
			{
				return std::nullopt;
			}
			std::stringstream ss;
			ss << file.rdbuf();
			return ss.str();
		}

		/** Make sure the local bundle has a manifest listing its layouts */
		bool ensureLocalManifest(std::string& error)
		{
			const std::filesystem::path manifest = s_localDir / "manifest.json";
			std::error_code ec;
			const bool exists = std::filesystem::exists(manifest, ec);
			if (ec)
			{
				error = fmt::format("can't look at {:s}: {:s}", manifest.string(), ec.message());
				return false;
			}
			if (exists)
			{
				return true;
			}
			const std::string text = fmt::format(R"({{
  "id": "{:s}",
  "name": "Changes made on the screen",
  "ui_api": "{:d}.{:d}",
  "layouts": ["layouts/*.json"]
}}
)",
												 LOCAL_BUNDLE,
												 UI_API_VERSION_MAJOR,
												 UI_API_VERSION_MINOR);
			return writeSafely(manifest, text, error);
		}
	} // namespace

	void set(std::vector<LayoutFile> files, std::filesystem::path localDir, std::vector<LoadIssue>& issues)
	{
		s_slots.clear();
		s_localDir = std::move(localDir);

		// The built-in layouts (the first of each slot) give the locks; each later one replaces the one before for the
		// same shape of screen
		using Key = std::pair<std::string, Orientation>;
		std::map<Key, const LayoutFile*> defaults;
		std::map<Key, const LayoutFile*> local;
		for (const auto& file : files)
		{
			SlotLayouts& slot = s_slots[file.layout.slot];
			if (!slot.locks)
			{
				slot.locks = file.layout;
			}
			(file.local ? local : defaults)[{file.layout.slot, file.layout.orientation}] = &file;
		}

		for (auto& [name, slot] : s_slots)
		{
			const Layout* locks = &*slot.locks;
			for (const Orientation orientation : {Orientation::Landscape, Orientation::Portrait})
			{
				Variant& variant = slot.exactly(orientation);
				if (auto it = defaults.find({name, orientation}); it != defaults.end())
				{
					variant.fallback = it->second->layout;
					repairInto(*variant.fallback, locks, it->second->file, issues);
				}
				if (auto it = local.find({name, orientation}); it != local.end())
				{
					variant.saved = it->second->layout;
					repairInto(*variant.saved, locks, it->second->file, issues);
				}
				else
				{
					variant.saved = variant.fallback;
				}
				variant.shown = variant.saved;
			}
		}
		for (const auto& [name, slot] : s_slots)
		{
			notify(name);
		}
	}

	void clear()
	{
		s_slots.clear();
		s_localDir.clear();
	}

	void setOrientation(Orientation orientation)
	{
		if (orientation == s_orientation)
		{
			return;
		}
		s_orientation = orientation;
		for (auto& [name, slot] : s_slots)
		{
			// Nothing previewed carries over: the editor ends an edit before the screen turns
			for (Variant* variant : {&slot.landscape, &slot.portrait})
			{
				variant->shown = variant->saved;
			}
		}
		for (const auto& [name, slot] : s_slots)
		{
			notify(name);
		}
	}

	Orientation orientation()
	{
		return s_orientation;
	}

	const Layout* find(std::string_view slot)
	{
		const Variant* variant = current(slot);
		return variant == nullptr || !variant->shown ? nullptr : &*variant->shown;
	}

	const Layout* defaultFor(std::string_view slot)
	{
		const Variant* variant = current(slot);
		return variant == nullptr || !variant->fallback ? nullptr : &*variant->fallback;
	}

	const Layout* locksFor(std::string_view slot)
	{
		const auto it = s_slots.find(slot);
		return it == s_slots.end() || !it->second.locks ? nullptr : &*it->second.locks;
	}

	std::vector<std::string> slots()
	{
		std::vector<std::string> names;
		for (const auto& [name, slot] : s_slots)
		{
			names.push_back(name);
		}
		return names;
	}

	bool save(Layout layout, std::string& error)
	{
		error.clear();
		SlotLayouts& slot = s_slots[layout.slot];
		repair(layout, slot.locks ? &*slot.locks : nullptr);
		Variant& variant = slot.exactly(layout.orientation);
		const bool isDefault = variant.fallback && layout == *variant.fallback;
		variant.saved = layout;
		variant.shown = layout;
		notify(layout.slot);

		if (s_localDir.empty())
		{
			return true;
		}
		const std::filesystem::path file = localFile(layout);
		std::error_code ec;
		if (isDefault)
		{
			// Back to the default: the user's own file would only stop later changes to the default showing
			std::filesystem::remove(file, ec);
			std::filesystem::remove(std::filesystem::path(file) += ".bak", ec);
			return true;
		}

		return ensureLocalManifest(error) && writeSafely(file, layout.toJson().dump(2) + "\n", error);
	}

	void preview(Layout layout)
	{
		SlotLayouts& slot = s_slots[layout.slot];
		repair(layout, slot.locks ? &*slot.locks : nullptr);
		Variant& variant = slot.exactly(layout.orientation);
		if (variant.shown && *variant.shown == layout)
		{
			return;
		}
		const std::string name = layout.slot;
		variant.shown = std::move(layout);
		notify(name);
	}

	void revert(std::string_view name)
	{
		Variant* variant = current(name);
		if (variant == nullptr || variant->shown == variant->saved)
		{
			return;
		}
		variant->shown = variant->saved;
		notify(name);
	}

	const Layout* saved(std::string_view name)
	{
		const Variant* variant = current(name);
		return variant == nullptr || !variant->saved ? nullptr : &*variant->saved;
	}

	void addListener(LayoutListener* listener)
	{
		s_listeners.push_back(listener);
	}

	void removeListener(LayoutListener* listener)
	{
		std::erase(s_listeners, listener);
	}

	bool writeSafely(const std::filesystem::path& file, std::string_view text, std::string& error)
	{
		if (!makeDirectories(file.parent_path(), error))
		{
			return false;
		}
		std::error_code ec;
		const bool exists = std::filesystem::exists(file, ec);
		if (ec)
		{
			error = fmt::format("can't look at {:s}: {:s}", file.string(), ec.message());
			return false;
		}
		if (exists)
		{
			// Keep the old contents first, the same way, so there is always a whole copy of one or the other
			auto old = readFile(file);
			std::filesystem::path backup = file;
			backup += ".bak";
			if (!old || !replace(backup, *old, error))
			{
				if (error.empty())
				{
					error = fmt::format("can't read {:s}", file.string());
				}
				return false;
			}
		}
		return replace(file, text, error);
	}

	bool removeSafely(const std::filesystem::path& dir, std::string& error)
	{
		std::error_code ec;
		const bool exists = std::filesystem::exists(dir, ec);
		if (ec)
		{
			error = fmt::format("can't look at {:s}: {:s}", dir.string(), ec.message());
			return false;
		}
		if (!exists)
		{
			return true;
		}
		std::filesystem::remove_all(dir, ec);
		if (ec)
		{
			error = fmt::format("can't delete {:s}: {:s}", dir.string(), ec.message());
			return false;
		}
		syncDirectory(dir.parent_path().empty() ? std::filesystem::path(".") : dir.parent_path());
		return true;
	}
} // namespace UI::Xml::Layouts
