/*
 * utils.cpp
 */

#include "utils.h"
#include <algorithm>
#include <filesystem>
#include <optional>
#include <vector>

// libpng, which LVGL decodes PNG images with too: pictures are read and written in the process's memory, never LVGL's
// heap, which the UI under test has mostly used, so a reference that fits on disk always fits here
#include <png.h>

namespace
{
	/** A picture: its size, then its pixels row by row, each red, green and blue */
	struct Picture
	{
		uint32_t width = 0;	 //!< In pixels
		uint32_t height = 0; //!< In pixels
		std::vector<uint8_t> rgb;
	};

	/** The display, drawn now */
	Picture drawDisplay()
	{
		lv_obj_invalidate(lv_screen_active());
		lv_refr_now(nullptr);
		const lv_draw_buf_t* buffer = lv_display_get_buf_active(nullptr);
		Picture picture{buffer->header.w, buffer->header.h, {}};
		picture.rgb.reserve(size_t{picture.width} * picture.height * 3);
		for (uint32_t y = 0; y < picture.height; y++)
		{
			const uint8_t* row = buffer->data + size_t{y} * buffer->header.stride;
			for (uint32_t x = 0; x < picture.width; x++)
			{
				const uint8_t* pixel = row + size_t{x} * 4; // Blue, green, red, unused
				picture.rgb.insert(picture.rgb.end(), {pixel[2], pixel[1], pixel[0]});
			}
		}
		return picture;
	}

	/** The picture in the PNG file at `path`; nullopt if it can't be read */
	std::optional<Picture> readPicture(const std::filesystem::path& path)
	{
		png_image image{};
		image.version = PNG_IMAGE_VERSION;
		if (png_image_begin_read_from_file(&image, path.c_str()) == 0)
		{
			LOG_ERROR("{:s} can't be read: {:s}", path.string(), image.message);
			return std::nullopt;
		}
		image.format = PNG_FORMAT_RGB;
		Picture picture{image.width, image.height, std::vector<uint8_t>(PNG_IMAGE_SIZE(image))};
		if (png_image_finish_read(&image, nullptr, picture.rgb.data(), 0, nullptr) == 0)
		{
			LOG_ERROR("{:s} can't be read: {:s}", path.string(), image.message);
			png_image_free(&image);
			return std::nullopt;
		}
		return picture;
	}

	/** Save `picture` as the PNG file `path`, making its folders if they're missing; whether it was saved */
	bool writePicture(const Picture& picture, const std::filesystem::path& path)
	{
		std::filesystem::create_directories(path.parent_path());
		png_image image{};
		image.version = PNG_IMAGE_VERSION;
		image.width = picture.width;
		image.height = picture.height;
		image.format = PNG_FORMAT_RGB;
		if (png_image_write_to_file(&image, path.c_str(), 0, picture.rgb.data(), 0, nullptr) == 0)
		{
			LOG_ERROR("{:s} can't be written: {:s}", path.string(), image.message);
			return false;
		}
		return true;
	}

	/** Where the picture that differs from reference `reference` is saved: beside it, with an `_err` suffix */
	std::filesystem::path errPath(const std::filesystem::path& reference)
	{
		std::filesystem::path err = reference;
		err.replace_filename(reference.stem().string() + "_err.png");
		return err;
	}
} // namespace

bool comparePicture(const char* path)
{
	const std::filesystem::path reference = std::filesystem::path(REF_IMGS_PATH) / path;
	const Picture drawn = drawDisplay();

	// Only a reference that isn't there is created. One that is there but can't be read fails, rather than being
	// replaced by whatever was drawn
	if (!std::filesystem::exists(reference))
	{
		LOG_WARN("{:s} was missing: created it from the display", reference.string());
		return writePicture(drawn, reference);
	}
	const std::optional<Picture> expected = readPicture(reference);
	if (!expected)
	{
		return false;
	}

	if (expected->width != drawn.width || expected->height != drawn.height)
	{
		LOG_ERROR("{:s} is {:d}x{:d}, the display {:d}x{:d}",
				  reference.string(),
				  expected->width,
				  expected->height,
				  drawn.width,
				  drawn.height);
		writePicture(drawn, errPath(reference));
		return false;
	}
	const auto [differs, _] = std::mismatch(expected->rgb.begin(), expected->rgb.end(), drawn.rgb.begin());
	if (differs != expected->rgb.end())
	{
		const size_t pixel = static_cast<size_t>(differs - expected->rgb.begin()) / 3;
		const auto colour = [&](const std::vector<uint8_t>& rgb)
		{ return (uint32_t{rgb[pixel * 3]} << 16) | (uint32_t{rgb[pixel * 3 + 1]} << 8) | rgb[pixel * 3 + 2]; };
		LOG_ERROR("{:s} differs first at x {:d}, y {:d}: expected {:06X}, drawn {:06X}",
				  reference.string(),
				  pixel % drawn.width,
				  pixel / drawn.width,
				  colour(expected->rgb),
				  colour(drawn.rgb));
		writePicture(drawn, errPath(reference));
		return false;
	}
	return true;
}
