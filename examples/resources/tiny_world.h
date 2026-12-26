#pragma once

#include "data/TileMap.h"

// Made by extras/scripts/maps/tilemap_to_h.py. Change the description and run the script again

// Size of the map
#define TINY_WORLD_MAP_WIDTH 20
#define TINY_WORLD_MAP_HEIGHT 15
#define TINY_WORLD_TILE_WIDTH 16
#define TINY_WORLD_TILE_HEIGHT 16

// Index of each layer
#define TINY_WORLD_LAYER_GROUND 0
#define TINY_WORLD_LAYER_OBJECTS 1

// Index of each prefab, for TileMap::addPlacement
#define TINY_WORLD_PREFAB_TREE_ORANGE 0
#define TINY_WORLD_PREFAB_TREE_GREEN 1
#define TINY_WORLD_PREFAB_GROVE_GREEN 2
#define TINY_WORLD_PREFAB_GROVE_ORANGE 3
#define TINY_WORLD_PREFAB_WELL 4
#define TINY_WORLD_PREFAB_COTTAGE_RED 5
#define TINY_WORLD_PREFAB_COTTAGE_GREY 6
#define TINY_WORLD_PREFAB_HOUSE_RED 7

// 5 effects: flags (1 = stamp, 2 = tint, 4 = alpha), alpha, tint amount, reserved, color
static const craft::TileEffectData tiny_world_effects[] = {
	{ 2, 0, 128, 0, 0x1c4a2e },
	{ 2, 0, 77, 0, 0x1c4a2e },
	{ 2, 0, 128, 0, 0x8a2a1c },
	{ 2, 0, 77, 0, 0x8a2a1c },
	{ 2, 0, 38, 0, 0x8a2a1c },
};

// 55 items: tile of the tilesheet, x, y, transforms, effect
static const craft::TileItemData tiny_world_items[] = {
	{ 3, 0, -32, 0x00, 0 },
	{ 15, 0, -16, 0x00, 0 },
	{ 4, 0, -32, 0x00, 0 },
	{ 16, 0, -16, 0x00, 0 },
	{ 4, 13, -52, 0x00, 1 },
	{ 4, 0, -34, 0x01, 0 },
	{ 16, 13, -36, 0x00, 1 },
	{ 4, 16, -32, 0x00, 0 },
	{ 4, 37, -29, 0x00, 2 },
	{ 16, 0, -18, 0x01, 0 },
	{ 16, 16, -16, 0x00, 0 },
	{ 16, 37, -13, 0x00, 2 },
	{ 3, 20, -53, 0x00, 3 },
	{ 3, -3, -30, 0x00, 4 },
	{ 15, 20, -37, 0x00, 3 },
	{ 3, 16, -32, 0x01, 0 },
	{ 3, 32, -35, 0x01, 5 },
	{ 15, -3, -14, 0x00, 4 },
	{ 15, 16, -16, 0x01, 0 },
	{ 15, 32, -19, 0x01, 5 },
	{ 92, 0, -32, 0x00, 0 },
	{ 104, 0, -16, 0x00, 0 },
	{ 52, 0, -48, 0x00, 0 },
	{ 53, 16, -48, 0x00, 0 },
	{ 54, 32, -48, 0x00, 0 },
	{ 64, 0, -32, 0x00, 0 },
	{ 67, 16, -32, 0x00, 0 },
	{ 66, 32, -32, 0x00, 0 },
	{ 72, 0, -16, 0x00, 0 },
	{ 85, 16, -16, 0x00, 0 },
	{ 75, 32, -16, 0x00, 0 },
	{ 48, 0, -48, 0x00, 0 },
	{ 49, 16, -48, 0x00, 0 },
	{ 50, 32, -48, 0x00, 0 },
	{ 60, 0, -32, 0x00, 0 },
	{ 63, 16, -32, 0x00, 0 },
	{ 62, 32, -32, 0x00, 0 },
	{ 76, 0, -16, 0x00, 0 },
	{ 89, 16, -16, 0x00, 0 },
	{ 79, 32, -16, 0x00, 0 },
	{ 52, 0, -48, 0x00, 0 },
	{ 53, 16, -48, 0x00, 0 },
	{ 55, 32, -48, 0x00, 0 },
	{ 54, 48, -48, 0x00, 0 },
	{ 64, 0, -32, 0x00, 0 },
	{ 65, 16, -32, 0x00, 0 },
	{ 65, 32, -32, 0x00, 0 },
	{ 66, 48, -32, 0x00, 0 },
	{ 72, 0, -16, 0x00, 0 },
	{ 84, 16, -16, 0x00, 0 },
	{ 85, 32, -16, 0x00, 0 },
	{ 75, 48, -16, 0x00, 0 },
	{ 83, 0, -16, 0x00, 0 },
	{ 5, 0, -16, 0x00, 0 },
	{ 29, 0, -16, 0x00, 0 },
};

// 0 tile stacks: first item, number of items, reserved
static const craft::TileStackData tiny_world_stacks[] = {
	{ 0, 0, 0 },
};

// 11 prefabs: first item, number of items, then the bounding box from the origin: x, y, width, height
static const craft::PrefabData tiny_world_prefab_list[] = {
	{ 0, 2, 0, -32, 16, 32 }, // tree_orange
	{ 2, 2, 0, -32, 16, 32 }, // tree_green
	{ 4, 8, 0, -52, 53, 55 }, // grove_green
	{ 12, 8, -3, -53, 51, 55 }, // grove_orange
	{ 20, 2, 0, -32, 16, 32 }, // well
	{ 22, 9, 0, -48, 48, 48 }, // cottage_red
	{ 31, 9, 0, -48, 48, 48 }, // cottage_grey
	{ 40, 12, 0, -48, 64, 48 }, // house_red
	{ 52, 1, 0, -16, 16, 16 },
	{ 53, 1, 0, -16, 16, 16 },
	{ 54, 1, 0, -16, 16, 16 },
};

static const craft::PrefabMapData tiny_world_prefabs = {
	.header = 0xB5706602,
	.prefabCount = 11,
	.stackCount = 0,
	.itemCount = 55,
	.effectCount = 5,
	.maxAbove = 53,
	.maxBelow = 3,
	.prefabs = tiny_world_prefab_list,
	.stacks = tiny_world_stacks,
	.items = tiny_world_items,
	.effects = tiny_world_effects,
};

// Layer 0 (ground): 20x15 cells. A value under 132 is a tile of the tilesheet, 0xffff is an
// empty cell, and any other value is a tile stack (value - 132)
static const uint16_t tiny_world_layer0_cells[] = {
	0,2,2,2,2,0,1,1,0,2,1,0,0,2,0,0,1,0,1,0,
	0,0,2,0,0,0,1,0,0,0,0,0,0,0,0,0,0,1,0,0,
	0,0,0,1,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,
	0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
	0,0,43,0,0,0,0,0,0,1,2,0,0,0,0,1,0,0,0,2,
	0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,1,0,0,0,
	0,1,0,1,0,0,0,1,0,0,0,1,0,0,0,0,0,0,0,0,
	0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
	13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,
	37,37,37,37,37,37,37,37,37,37,37,37,37,37,37,37,37,37,37,37,
	0,0,0,0,0,0,2,1,0,0,2,0,0,0,0,0,0,0,0,0,
	0,0,2,0,0,0,0,0,0,0,0,0,1,0,0,0,1,0,0,0,
	0,0,0,0,2,1,0,0,0,0,0,0,0,0,0,0,43,0,0,0,
	0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,1,0,0,0,0,
	1,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,
};

// Layer 1 (objects): 15 placements, sorted by y: x, y, prefab, flags, effect
static const craft::PlacementData tiny_world_layer1_placements[] = {
	{ 16, 48, 10, 0, 0 },
	{ 64, 64, 5, 0, 0 },
	{ 144, 64, 1, 0, 0 },
	{ 160, 64, 2, 0, 0 },
	{ 48, 112, 0, 0, 0 },
	{ 96, 112, 4, 0, 0 },
	{ 144, 112, 1, 0, 0 },
	{ 192, 112, 8, 0, 0 },
	{ 0, 112, 9, 0, 0 },
	{ 240, 208, 7, 0, 0 },
	{ 206, 213, 1, 0, 0 },
	{ 128, 218, 3, 0, 0 },
	{ 32, 224, 6, 0, 0 },
	{ 100, 224, 1, 0, 0 },
	{ 197, 224, 9, 0, 0 },
};

// The layers: cells, placements, number of placements, flags (1 = no transparent pixels), reserved
static const craft::TileMapLayerData tiny_world_layers[] = {
	{ tiny_world_layer0_cells, nullptr, 0, 1, 0 },
	{ nullptr, tiny_world_layer1_placements, 15, 0, 0 },
};

static const craft::TileMapData tiny_world_map = {
	.header = 0xB5746D02,
	.width = 20,
	.height = 15,
	.layerCount = 2,
	.reserved = 0,
	.tilesheetTileCount = 132,
	.layers = tiny_world_layers,
};
