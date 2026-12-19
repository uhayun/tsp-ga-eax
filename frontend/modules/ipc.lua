local json = require("json")
local socket = require("socket")

local client

local M = {}

function M.connect(port_num)
    local address = "127.0.0.1"

    print("Connecting to port: " .. port_num)

    client = socket.tcp()

    -- If not connected within N seconds, throw an error
    client:settimeout(15)

    local valid, err = client:connect(address, port_num)
    if not valid then
        error("TCP connection failed: " .. tostring(err))
    end
end

function M.fetch_cities()
    local buffer, err = client:receive("*l")
    if not buffer then
        error("Failed to receive cities: " .. tostring(err))
    end

    local valid, decoded = pcall(json.decode, buffer)
    if not valid then
        error("Failed to parse JSON cities array: " .. tostring(decoded))
    end

    return decoded
end

local pending = ""

function M.fetch_tour()
    if not client then
        return nil
    end

    local buffer, err, partial = client:receive("*l", pending)
    if not buffer then
        if err == "timeout" then
            pending = partial
            return nil
        end
        if err == "closed" then
            pending = ""
            M.close()
            return nil
        end

        error("Failed to receive tour: " .. err)
    end

    pending = ""

    local valid, decoded = pcall(json.decode, buffer)
    if not valid then
        error("Failed to parse JSON tour array: " .. tostring(decoded))
    end

    return decoded
end

function M.close()
    if client then
        client:close()
        client = nil
    end

    pending = ""
end

function M.ack()
    if not client then
        return false
    end

    local valid, err = client:send("\n")

    if not valid then
        error("Failed to acknowledge backend: " .. tostring(err))
    end

    return true
end

function M.set_nonblocking()
    return client:settimeout(0)
end

return M
