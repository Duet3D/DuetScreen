/*
 * FileBrowserPresenter.cpp
 */

#include "FileBrowserPresenter.h"
#include "Comm/FileInfoCache.h"
#include "Debug.h"
#include "Hardware/Usb.h"
#include "ObjectModel/Directories.h"
#include "ObjectModel/PrinterStatus.h"
#include "UI/Core/Model.h"
#include "UI/Core/Navigation.h"
#include "UI/Xml/Data/DataSources.h"
#include "UI/Xml/Data/FilesSource.h"
#include "UI/Xml/Data/UsbSource.h"
#include "i18n/i18n.h"
#include "utils/StorageHelper.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iterator>

namespace UI
{
	namespace
	{
		/** The directory type of `folder` */
		OM::Directories::DirectoryType directoryOf(FileBrowserPresenter::BaseFolder folder)
		{
			return folder == FileBrowserPresenter::BaseFolder::MACROS ? OM::Directories::DirectoryType::MACROS
																	  : OM::Directories::DirectoryType::GCODES;
		}

		/** A sort button's text: its name, with an arrow for the direction if it is the order in use */
		std::string sortText(const char* key, bool inUse, bool descending)
		{
			if (!inUse)
			{
				return _(key);
			}
			return fmt::format("{:s} {:s}", descending ? LV_SYMBOL_DOWN : LV_SYMBOL_UP, _(key));
		}

		/** `text` with its letters in lower case, so names can be compared whatever their case */
		std::string lowerCase(std::string_view text)
		{
			std::string lower(text);
			std::transform(lower.begin(),
						   lower.end(),
						   lower.begin(),
						   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return lower;
		}
	} // namespace

	void FileRow::fields(Xml::FieldVisitor& f)
	{
		f.field("name", name, "Shown name; a macro's \"12_\" ordering prefix is left out");
		f.field("detail",
				detail,
				"Under its name: its job's time and filament once the printer has said, e.g. \"2 h 40 min · 12.4 m\"; "
				"else its date and size, e.g. \"2025-03-18 18:21 · 1.2 MB\"; a folder's date");
		f.field("thumbnail", thumbnail, "Thumbnail image path, or empty if there is none (yet)");
		f.field("is_folder", isFolder, "1 for a folder, else 0");
		f.field(
			"picture", picture, "What its picture is: 0 a file icon (no thumbnail yet), 1 its thumbnail, 2 a folder");
	}

	void FileRow::showPicture(bool folder, const std::string& path)
	{
		thumbnail.set(folder ? std::string() : path);
		picture.set(static_cast<int32_t>(folder			? Picture::FolderIcon
										 : path.empty() ? Picture::FileIcon
														: Picture::Thumbnail));
	}

	void CrumbRow::fields(Xml::FieldVisitor& f)
	{
		f.field("name", name, "The folder's name");
		f.field("last", last, "1 for the open folder, else 0 (the others can be tapped to go back up)");
	}

	FileBrowserPresenter::FileBrowserPresenter(std::string name, Settings settings)
		: XmlPresenter(std::move(name))
		, m_settings(std::move(settings))
	{
		action("files.open",
			   "Open the folder, or ask to start the job or run the macro. From a row of `files`.",
			   [this](const Xml::ActionArgs& args)
			   {
				   if (const auto* row = args.row<FileRow>())
				   {
					   open(*row);
				   }
			   });
		action("files.crumb",
			   "Open that folder. From a row of `crumbs`.",
			   [this](const Xml::ActionArgs& args)
			   {
				   if (const auto* row = args.row<CrumbRow>())
				   {
					   openFolder(row->path);
				   }
			   });
		action("files.sort",
			   "Sort by the line of `sort_options` picked (value_confirmed of a <ds_choice>): by name, date or size; "
			   "choosing the order in use reverses it. Remembered.",
			   [this](const Xml::ActionArgs& args)
			   {
				   const auto index = args.value();
				   if (!index || *index < 0 || *index > static_cast<int>(SortBy::SIZE))
				   {
					   LOG_WARN("files.sort needs the line of sort_options picked");
					   return;
				   }
				   const auto by = static_cast<SortBy>(*index);
				   m_sortDescending = by == m_sortBy ? !m_sortDescending : m_sortDescending;
				   m_sortBy = by;
				   StorageHelper::setData(m_settings.sortBy, m_sortBy);
				   StorageHelper::setData(m_settings.sortDescending, m_sortDescending);
				   showFiles();
			   });
		action("files.up",
			   "Open the folder above the open one",
			   [this](const Xml::ActionArgs&)
			   {
				   if (m_folder.empty())
				   {
					   return;
				   }
				   // "parts/brackets/" goes up to "parts/"
				   const size_t slash = m_folder.find_last_of('/', m_folder.size() - 2);
				   const std::string above = slash == std::string::npos ? std::string() : m_folder.substr(0, slash + 1);
				   openFolder(above);
			   });
		action("files.mode",
			   "Show the files as a `list` or as `tiles`, as `arg` says. Remembered.",
			   [this](const Xml::ActionArgs& args)
			   { setDisplayMode(args.arg == "tiles" ? DisplayMode::Tile : DisplayMode::List); });
		action("files.refresh", "Read the folder again", [this](const Xml::ActionArgs&) { requestFiles(); });
		action("files.search",
			   "Open the search line, or close it and show every file again",
			   [this](const Xml::ActionArgs&) { showSearch(m_searching.get() == 0); });
		action("files.find",
			   "Show only the files and folders whose names hold the search line's text (`value_changed` on it), "
			   "whatever the letters' case",
			   [this](const Xml::ActionArgs& args) { setSearch(args.text()); });
		action("files.clear_search",
			   "Empty the search line, showing every file again",
			   [this](const Xml::ActionArgs&) { setSearch(""); });
	}

	void FileBrowserPresenter::fields(Xml::FieldVisitor& f)
	{
		f.list("files", m_files, "One row per file and folder in the open folder, in the chosen order");
		f.list("crumbs", m_crumbs, "The open folder's path from the base folder down, e.g. \"0:/gcodes\", \"parts\"");
		f.field("sort", m_sort, "Order: 0 by name, 1 by date, 2 by size");
		f.field("sort_options",
				m_sortOptions,
				"The orders, one per line, for a <ds_choice>: by name, date and size, the one in use with an arrow "
				"showing its direction");
		f.field("tiles", m_tiles, "1 when files are shown as tiles, 0 as a list");
		f.field(
			"in_subfolder", m_inSubfolder, "1 while a folder below the base folder is open (so there is one above)");
		f.field("empty", m_empty, "1 once the open folder has been read and has nothing in it, else 0");
		f.field("no_drive", m_noDrive, "1 when the browser shows USB drives and none is plugged in, else 0");
		f.field("searching", m_searching, "1 while the search line is open, else 0");
		f.field("search", m_searchText, "What is typed into the search line; `files` holds only what it finds");
		f.field("no_match", m_noMatch, "1 when the open folder has files and folders but the search finds none");
	}

	void FileBrowserPresenter::onInit()
	{
		m_sortBy = StorageHelper::getData(m_settings.sortBy);
		m_sortDescending = StorageHelper::getData(m_settings.sortDescending);
		showSort();
		setDisplayMode(StorageHelper::getData(m_settings.displayMode));

		if (onUsb())
		{
			// Drives coming and going change what is at the top: start there again
			registerEventListener<EventType::UsbDrive>([this](const std::string&, bool) { openFolder(""); });
			return;
		}
		registerEventListener<EventType::ThumbnailData>(this, &FileBrowserPresenter::thumbnailReceived);
		registerEventListener<EventType::FileInfo>(this, &FileBrowserPresenter::fileInfoReceived);
		// A different printer has different folders
		registerEventListener<EventType::PrinterUniqueId>([this]() { openFolder(""); });
		// The base folder can arrive after the browser opens, and its files can't be asked for until then; it is noted
		// here, on the UI's thread, and an open browser lists the folder again
		m_directoriesWatch = Xml::OmWatch({"directories"},
										  [this]
										  {
											  if (isActive())
											  {
												  requestFiles(); // notes the base folder too
											  }
											  else
											  {
												  m_baseFolder = baseFolderPath();
												  showCrumbs();
											  }
										  });
		// The printer counts each volume's changes to its files: an upload or a deletion lists the folder again
		m_filesWatch = Xml::OmWatch({"seqs.volChanges"},
									[this]
									{
										if (isActive())
										{
											requestFiles();
										}
									});
	}

	void FileBrowserPresenter::onActivate()
	{
		if (onUsb() || !OM::GetPrinterUniqueId().empty())
		{
			requestFiles();
		}
	}

	void FileBrowserPresenter::onDisconnect()
	{
		if (onUsb())
		{
			return; // the drives are the screen's
		}
		UI_LOCK();
		m_items.clear();
		m_shown.clear();
		m_files.clear();
		m_empty.set(0);
		m_noMatch.set(0);
	}

	void FileBrowserPresenter::openFolder(std::string_view folder)
	{
		// The search was for the folder left
		showSearch(false);
		m_folder = folder;
		if (!m_folder.empty() && m_folder.back() != '/')
		{
			m_folder += '/';
		}
		m_inSubfolder.set(m_folder.empty() ? 0 : 1);
		m_baseFolder = baseFolderPath();
		showCrumbs();
		requestFiles();
	}

	void FileBrowserPresenter::requestFiles()
	{
		ZoneScoped;
		if (onUsb())
		{
			listUsb();
			return;
		}
		// The listing arrives on the connection's thread, where the object model can't be read under the UI lock:
		// note the base folder now, for its path, which shows while the folder is listed
		m_baseFolder = baseFolderPath();
		showCrumbs();
		// The reply may come after the browser has gone
		std::weak_ptr<XmlPresenter> self = weak_from_this();
		OM::FileSystem::RequestFiles(
			directoryOf(m_settings.folder),
			m_folder,
			[self](OM::FileSystem::ItemList items)
			{
				if (auto presenter = self.lock())
				{
					static_cast<FileBrowserPresenter&>(*presenter).receiveFiles(std::move(items));
				}
			},
			true);
	}

	void FileBrowserPresenter::listUsb()
	{
		ZoneScoped;
		m_baseFolder = baseFolderPath();
		const std::vector<std::string> drives = USB::UsbMonitor::getInstance().getMountedDrives();
		m_noDrive.set(drives.empty() ? 1 : 0);
		OM::FileSystem::ItemList items;
		if (drives.size() > 1 && m_folder.empty())
		{
			// Each drive is a folder at the top
			for (const std::string& drive : drives)
			{
				const std::filesystem::path path(drive);
				auto folder = std::make_shared<OM::FileSystem::FileSystemItem>(
					OM::FileSystem::FileSystemItemType::folder, path.filename().string());
				folder->SetPath(path.parent_path().string());
				items.push_back(std::move(folder));
			}
		}
		else if (!drives.empty())
		{
			auto listed = OM::FileSystem::ListLocalFolder(m_baseFolder + "/" + m_folder);
			if (!listed)
			{
				LOG_WARN("Couldn't list {:s}{:s}: {:s}", m_baseFolder, m_folder, listed.error());
			}
			items = listed.value_or(OM::FileSystem::ItemList());
		}
		m_items.clear();
		receiveFiles(std::move(items));
		if (drives.empty())
		{
			m_empty.set(0); // no drive says so instead
		}
	}

	void FileBrowserPresenter::receiveFiles(OM::FileSystem::ItemList items)
	{
		ZoneScoped;
		UI_LOCK();
		std::erase(items, nullptr);
		m_items = std::move(items);
		m_empty.set(m_items.empty() ? 1 : 0);
		showCrumbs(); // The path of the listing shown
		showFiles();
	}

	void FileBrowserPresenter::showFiles()
	{
		ZoneScoped;
		UI_LOCK();
		OM::FileSystem::SortFilesBy(m_items, m_sortBy, m_sortDescending);
		showSort();
		m_shown.clear();
		std::copy_if(m_items.begin(),
					 m_items.end(),
					 std::back_inserter(m_shown),
					 [this](const OM::FileSystem::ItemPtr& item) { return found(*item); });
		m_noMatch.set(!m_items.empty() && m_shown.empty() ? 1 : 0);
		m_files.sync(
			m_shown.size(),
			[this](FileRow& row, size_t i)
			{
				const auto& item = *m_shown[i];
				const bool isFolder = item.GetType() == OM::FileSystem::FileSystemItemType::folder;
				row.name.set(Xml::FilesSource::shownName(item.GetName(), m_settings.folder == BaseFolder::MACROS));
				row.detail.set(Xml::FilesSource::detail(item));
				row.isFolder.set(isFolder ? 1 : 0);
				// Only the printer's jobs have thumbnails
				row.showPicture(isFolder,
								isFolder || onUsb() ? std::string()
													: Xml::FilesSource::thumbnail(
														  item.GetPath(), Comm::FileInfoCache::ThumbnailSize::small));
			});
	}

	void FileBrowserPresenter::setSearch(std::string_view text)
	{
		m_searchText.set(std::string(text));
		const std::string search = lowerCase(text);
		if (search == m_search)
		{
			return;
		}
		m_search = search;
		showFiles();
	}

	void FileBrowserPresenter::showSearch(bool shown)
	{
		if (!shown)
		{
			setSearch("");
		}
		m_searching.set(shown ? 1 : 0);
	}

	bool FileBrowserPresenter::found(const OM::FileSystem::FileSystemItem& item) const
	{
		if (m_search.empty())
		{
			return true;
		}
		return lowerCase(Xml::FilesSource::shownName(item.GetName(), m_settings.folder == BaseFolder::MACROS))
				   .find(m_search) != std::string::npos;
	}

	void FileBrowserPresenter::showCrumbs()
	{
		// The base folder, named for what it holds ("Jobs", not "0:/gcodes"), then each folder below it
		std::vector<std::pair<std::string, std::string>> crumbs; // Name and path below the base folder
		if (!m_baseFolder.empty())
		{
			crumbs.emplace_back(_(onUsb()									? "usb.title"
								  : m_settings.folder == BaseFolder::MACROS ? "file.macros"
																			: "file.jobs"),
								"");
			std::string path;
			size_t start = 0;
			while (start < m_folder.size())
			{
				const size_t end = std::min(m_folder.find('/', start), m_folder.size());
				if (end > start)
				{
					path += m_folder.substr(start, end - start) + '/';
					crumbs.emplace_back(m_folder.substr(start, end - start), path);
				}
				start = end + 1;
			}
		}

		m_crumbs.sync(crumbs.size(),
					  [&](CrumbRow& row, size_t i)
					  {
						  row.name.set(crumbs[i].first);
						  row.path = crumbs[i].second;
						  row.last.set(i + 1 == crumbs.size() ? 1 : 0);
					  });
	}

	void FileBrowserPresenter::showSort()
	{
		m_sort.set(static_cast<int32_t>(m_sortBy));
		m_sortOptions.set(fmt::format("{:s}\n{:s}\n{:s}",
									  sortText("file.sort_by_name", m_sortBy == SortBy::NAME, m_sortDescending),
									  sortText("file.sort_by_date", m_sortBy == SortBy::DATE, m_sortDescending),
									  sortText("file.sort_by_size", m_sortBy == SortBy::SIZE, m_sortDescending)));
	}

	void FileBrowserPresenter::setDisplayMode(DisplayMode mode)
	{
		StorageHelper::setData(m_settings.displayMode, mode);
		m_tiles.set(mode == DisplayMode::Tile ? 1 : 0);
	}

	void FileBrowserPresenter::open(const FileRow& row)
	{
		ZoneScoped;
		MODEL_LOCK();
		const auto index = static_cast<size_t>(row.index.get());
		if (index >= m_shown.size())
		{
			return;
		}
		const auto& item = *m_shown[index];
		if (item.GetType() == OM::FileSystem::FileSystemItemType::folder)
		{
			// The folder's path below the base folder
			std::string path = item.GetPath();
			const std::string base =
				onUsb() ? m_baseFolder + "/" : OM::Directories::GetDirectory(directoryOf(m_settings.folder));
			openFolder(path.starts_with(base) ? path.substr(base.size()) : path);
			return;
		}

		if (onUsb())
		{
			if (auto* usb = Xml::DataSources::find<Xml::UsbSource>())
			{
				usb->ask(item);
			}
			return;
		}
		auto* files = Xml::DataSources::find<Xml::FilesSource>();
		if (files == nullptr)
		{
			LOG_WARN("The files source isn't running");
			return;
		}
		if (m_settings.folder == BaseFolder::MACROS)
		{
			files->askRun(item);
		}
		else
		{
			files->askStart(item);
		}
	}

	void FileBrowserPresenter::thumbnailReceived(const std::string& path)
	{
		ZoneScoped;
		UI_LOCK();
		if (FileRow* row = rowOf(path))
		{
			row->showPicture(false, Xml::FilesSource::thumbnail(path, Comm::FileInfoCache::ThumbnailSize::large));
		}
	}

	void FileBrowserPresenter::fileInfoReceived(const std::string& path)
	{
		ZoneScoped;
		UI_LOCK();
		if (FileRow* row = rowOf(path))
		{
			row->detail.set(Xml::FilesSource::detail(*m_shown[static_cast<size_t>(row->index.get())]));
		}
	}

	FileRow* FileBrowserPresenter::rowOf(const std::string& path)
	{
		for (size_t i = 0; i < m_shown.size() && i < m_files.size(); i++)
		{
			if (m_shown[i]->GetPath() == path)
			{
				return &m_files[i];
			}
		}
		return nullptr;
	}

	std::string FileBrowserPresenter::baseFolderPath() const
	{
		if (onUsb())
		{
			const std::vector<std::string> drives = USB::UsbMonitor::getInstance().getMountedDrives();
			if (drives.empty())
			{
				return {};
			}
			return drives.size() == 1 ? drives.front() : std::filesystem::path(drives.front()).parent_path().string();
		}
		std::string path = OM::Directories::GetDirectory(directoryOf(m_settings.folder));
		if (!path.empty() && path.back() == '/')
		{
			path.pop_back();
		}
		return path;
	}
} // namespace UI
