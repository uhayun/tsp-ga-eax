local mercator = require("modules.pseudo_mercator")

local https = require("https")
local json = require("json")

local M = {}

local MAP_H, MAP_W = 640, 640
local MAP_SCALE = 2

local MAP_SIZE_ZOOM0 = 256 -- Points-wide for zoom 0
local MAX_ZOOM = 18        -- The max zoom Google Maps Static API allows
local PADDING = 1.05       -- Extra 5% room - so no city could lie on map edge

-- Builds and returns the bounding box (`min_x`, `max_x`, `min_y`, `max_y`) enclosing all coordinates in `cities_ordered_pair`.
local get_bounding_map_frame = function(cities_ordered_pair)
    local bounds = {
        min_x = math.huge,
        max_x = -math.huge,
        min_y = math.huge,
        max_y = -math.huge,
    }

    for _, city in ipairs(cities_ordered_pair) do
        bounds.min_x = math.min(bounds.min_x, city.x)
        bounds.max_x = math.max(bounds.max_x, city.x)
        bounds.min_y = math.min(bounds.min_y, city.y)
        bounds.max_y = math.max(bounds.max_y, city.y)
    end

    -- Representing map frame's 4 corners
    return bounds
end

-- Computes the midpoint of the map bounds and returns its unprojected geographic center coordinates
local function get_map_center(bounds)
    local midd_x, midd_y = (bounds.min_x + bounds.max_x) / 2, (bounds.min_y + bounds.max_y) / 2

    return mercator.unproject(midd_x, midd_y)
end

-- Returns the highest integer zoom level that fits the padded bounds inside the map dimensions
local function get_map_zoom(bounds)
    local frame_w, frame_h =
        (bounds.max_x - bounds.min_x) * PADDING, (bounds.max_y - bounds.min_y) * PADDING

    -- Begin most zoomed in, zoom out until all cities are in padded frame
    for zoom = MAX_ZOOM, 0, -1 do
        local map_size = MAP_SIZE_ZOOM0 * 2 ^ zoom

        if frame_w * map_size <= MAP_W and frame_h * map_size <= MAP_H then
            return zoom
        end
    end

    return 0
end

-- Computes and returns the map center coordinates and zoom level needed to frame all city coordinates
function M.get_view(cities_coords)
    local bounds = get_bounding_map_frame(mercator.project_all(cities_coords))

    local center_lat, center_lng = get_map_center(bounds)

    return {
        center_lng = center_lng,
        center_lat = center_lat,
        zoom = get_map_zoom(bounds),
    }
end

-- Projects geographic city coordinates into pixel coordinates on the map image for the given view
function M.project_to_img(cities_coords, view, map_img)
    -- Width of the whole world in image pixels at this zoom
    local world_px = MAP_SIZE_ZOOM0 * 2 ^ view.zoom * MAP_SCALE

    local center = mercator.project_all({ { lat = view.center_lat, lng = view.center_lng } })[1]
    local half_w, half_h = map_img:getWidth() / 2, map_img:getHeight() / 2

    local pts = mercator.project_all(cities_coords)
    for _, pt in ipairs(pts) do
        -- distance from center, in pixels, measured from the image's middle
        pt.x = half_w + (pt.x - center.x) * world_px
        pt.y = half_h + (pt.y - center.y) * world_px
    end

    return pts
end

local http_ok = 200

-- Downloads map image of the given cities and view from the proxy and returns a LÖVE2D image object (or nil and an error message on failure)
function M.fetch(proxy_url, cities_coords, view)
    print("Map requesting begins")

    local valid, status_code, body = pcall(https.request, proxy_url .. "/v1/map", {
        method = "POST",
        headers = { ["Content-Type"] = "application/json" },
        data = json.encode({
            center = { lat = view.center_lat, lng = view.center_lng },
            zoom = view.zoom,
            markers = cities_coords,
        }),
    })
    if not valid then
        return nil, "Request error: " .. tostring(status_code)
    end

    print(
        "Map request done: status="
        .. tostring(status_code)
        .. " bytes="
        .. tostring(body and #body)
    )

    if status_code ~= http_ok then
        local snippet = tostring(body):sub(1, 200):gsub("[^%g ]", "?")
        return nil, "HTTP code: " .. tostring(status_code) .. " " .. snippet
    end

    -- Since Google's terms mostly don't allow caching their maps, request a new map file each run
    return love.graphics.newImage(love.filesystem.newFileData(body, "map.png"))
end

-- Calculates the uniform scale factor and centered screen offsets needed to fit the map image inside the window with no distortion
function M.get_map_placement(map_img)
    local win_w, win_h = love.graphics.getDimensions()
    local img_w, img_h = map_img:getWidth(), map_img:getHeight()

    -- Same scale for both axes - prevent image distorting:
    -- largest factor which fits the whole image
    local scale = math.min(win_w / img_w, win_h / img_h)

    local offset_x, offset_y = (win_w - img_w * scale) / 2, (win_h - img_h * scale) / 2

    return scale, offset_x, offset_y
end

return M
