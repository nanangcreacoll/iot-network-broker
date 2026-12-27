#pragma once

#include <string>
#include <charconv>
#include <fstream>
#include <iostream>
#include <string_view>
#include <optional>
#include <filesystem>

namespace iot::core
{
	struct ServerConfig
	{
		unsigned short port{8080};
		unsigned short max_epoll_events{64};
		unsigned long read_buffer_size{4096};
		unsigned long ring_buffer_capacity{1024};
	};

	class ConfigLoader
	{
	public:
		[[nodiscard]] static ServerConfig load(const std::string &filePath = "config.ini")
		{
			ServerConfig config;

			if (filePath.empty())
			{
				std::cerr << "Config file path is empty." << std::endl;
				return config;
			}

			if (!std::filesystem::exists(filePath))
			{
				std::cerr << "Config file does not exist: " << filePath << std::endl;
				return config;
			}

			std::ifstream file(filePath);
			if (!file.is_open())
			{
				std::cerr << "Failed to open config file: " << filePath << std::endl;
				return config;
			}

			std::string line;
			while (std::getline(file, line))
			{
				std::string_view sv = ConfigLoader::trim(line);

				if (sv.empty() || sv.starts_with('#') || sv.starts_with(';') || sv.starts_with('['))
					continue;

				const auto equalPos = sv.find('=');
				if (equalPos == std::string_view::npos)
					continue;

				const auto key = ConfigLoader::trim(sv.substr(0, equalPos));
				const auto value = ConfigLoader::trim(sv.substr(equalPos + 1));

				ConfigLoader::apply(config, key, value);
			}
			
			return config;
		}

		[[nodiscard]] static std::string findConfigFile(const std::filesystem::path &installedPath)
		{
			const auto configPath = installedPath.is_absolute()
				? installedPath
				: std::filesystem::read_symlink("/proc/self/exe").parent_path() / installedPath;
			if (std::filesystem::exists(configPath))
				return configPath.string();

			return "config.ini";
		}

	private:
		[[nodiscard]] static std::string_view trim(std::string_view sv) noexcept
		{
			const auto start = sv.find_first_not_of(" \t\n\r\f\v");
			if (start == std::string_view::npos)
				return {};
			const auto end = sv.find_last_not_of(" \t\n\r\f\v");
			return sv.substr(start, end - start + 1);
		}

		template <typename T>
		[[nodiscard]] static std::optional<T> parseNumber(std::string_view sv) noexcept
		{
			T result{};
			const auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), result);
			if (ec == std::errc() && ptr == sv.data() + sv.size())
				return result;
			return std::nullopt;
		}

		static void apply(ServerConfig &config, std::string_view key, std::string_view value) noexcept
		{
			if (key == "port")
			{
				if (auto parsed = ConfigLoader::parseNumber<unsigned short>(value)) config.port = *parsed;
			}
			else if (key == "max_epoll_events")
			{
				if (auto parsed = ConfigLoader::parseNumber<unsigned short>(value)) config.max_epoll_events = *parsed;
			}
			else if (key == "read_buffer_size")
			{
				if (auto parsed = ConfigLoader::parseNumber<unsigned long>(value)) config.read_buffer_size = *parsed;
			}
			else if (key == "ring_buffer_capacity")
			{
				if (auto parsed = ConfigLoader::parseNumber<unsigned long>(value)) config.ring_buffer_capacity = *parsed;
			}
		}
	};
}