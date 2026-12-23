local ipc = require("modules.ipc")
local map = require("modules.map")

local FALLBACK_PORT_NUM = 56767 -- Inside of IANA private/dynamic range (49152–65535)

function love.load(arg)
    print("Lua started!")
    ipc.connect(tonumber(arg[1]) or FALLBACK_PORT_NUM)

    local cities_coords = ipc.fetch_cities()
    print("Cities valid!" .. #cities_coords)
    ipc.ack() -- Acknowledge backend can send the first tour
    ipc.set_nonblocking()

    local view = map.get_view(cities_coords)
    MAP_IMG = assert(map.fetch(map.build_url(cities_coords, view)))
    print("Map valid!")

    SCALE, OFFSET_X, OFFSET_Y = map.get_map_placement(MAP_IMG)

    CITIES_ORDERED_PAIR = map.project_to_img(cities_coords, view, MAP_IMG)
    print("Done loading")
end

local got_tour = false
local ack_pending = false

function love.update()
    -- The previous tour was drawn last frame - so tell the backend to send the next one
    if ack_pending then
        ipc.ack()
        ack_pending = false
    end

    local tour = ipc.fetch_tour()
    if tour then
        CURR_TOUR = tour
        ack_pending = true

        if not got_tour then
            got_tour = true
            print("1st tour received!")
        end
    end
end

function love.draw()
    -- Reset background color to white to avoid tinting stuff when drawing
    love.graphics.setColor(1, 1, 1)

    love.graphics.push()
    love.graphics.translate(OFFSET_X, OFFSET_Y)
    love.graphics.scale(SCALE)

    love.graphics.draw(MAP_IMG, 0, 0)
    love.graphics.setLineWidth(2 / SCALE) -- stays 2 px on screen


    -- Draw tour on map each generation
    if CURR_TOUR then
        local N = #CURR_TOUR
        local DARKEST = 0.25
        local BRIGHTEST = 1.0
        local red = BRIGHTEST
        local STEP = (BRIGHTEST - DARKEST) / math.max((N - 1), 1)

        for i = 1, N do
            -- C++ is 0-based, Lua is 1-based - so add to the tour indices
            local city = CITIES_ORDERED_PAIR[CURR_TOUR[i] + 1]
            local next_city = CITIES_ORDERED_PAIR[CURR_TOUR[i % N + 1] + 1]

            love.graphics.setColor(red, 0, 0)
            love.graphics.line(city.x, city.y, next_city.x, next_city.y)

            red = math.max(DARKEST, red - STEP)
        end
    end

    love.graphics.pop()
    love.graphics.setColor(1, 1, 1)
end

function love.resize()
    SCALE, OFFSET_X, OFFSET_Y = map.get_map_placement(MAP_IMG)
end

function love.quit()
    print("Quitting!")
    ipc.close()
end
