#pragma once

#include <cstdint>
#include <map>
#include <optional>

class InventoryBoxGrid
{
public:
	static constexpr int columns = 6;
	static constexpr int rows = 5;

	struct Position
	{
		int x;
		int y;
	};

	enum class FitResult { fits, invalid_size, outside_grid, occupied };

	bool Place(std::uint16_t id, Position position, int width, int height, FitResult* result = nullptr)
	{
		const auto fit = CheckPlacement(id, position, width, height);
		if (result)
			*result = fit;
		if (fit != FitResult::fits)
			return false;
		placements[id] = {position, width, height};
		return true;
	}

	std::optional<Position> PlaceAutomatically(std::uint16_t id, int width, int height)
	{
		const auto existing = placements.find(id);
		if (existing != placements.end())
		{
			const auto position = existing->second.position;
			if (Place(id, position, width, height))
				return position;
		}
		for (int y = 0; y < rows; ++y)
			for (int x = 0; x < columns; ++x)
				if (Place(id, {x, y}, width, height))
					return Position{x, y};
		return std::nullopt;
	}

	void Remove(std::uint16_t id) { placements.erase(id); }
	void Clear() { placements.clear(); }

private:
	struct Placement
	{
		Position position;
		int width;
		int height;
	};

	FitResult CheckPlacement(std::uint16_t id, Position pos, int width, int height) const
	{
		if (width <= 0 || height <= 0 || width > columns || height > rows)
			return FitResult::invalid_size;
		if (pos.x < 0 || pos.y < 0 || pos.x > columns - width || pos.y > rows - height)
			return FitResult::outside_grid;
		for (const auto& [otherId, other] : placements)
		{
			const auto origin = other.position;
			if (otherId != id && pos.x < origin.x + other.width && origin.x < pos.x + width &&
				pos.y < origin.y + other.height && origin.y < pos.y + height)
				return FitResult::occupied;
		}
		return FitResult::fits;
	}

	std::map<std::uint16_t, Placement> placements;
};
