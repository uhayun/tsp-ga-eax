local json = require("json")
local socket = require("socket")

local client

local M = {}

-- Connects the client to localhost on with an unoccupied genarated port number (15s timeout) using TCP protocol, throwing an error on failure
function M.connect(port_num)
    local address = "127.0.0.1"

    print("Connecting to port: " .. port_num)

    client = socket.tcp()

    -- If not connected within 15 seconds, throw an error
    client:settimeout(15)

    local valid, err = client:connect(address, port_num)
    if not valid then
        error("TCP connection failed: " .. tostring(err))
    end
end

--- Reads a line of JSON from the TCP connection and returns the decoded cities array, throwing an error on read or parse failure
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

-- On window close, closes the active TCP connection and clears the pending buffer
function M.close()
    if client then
        client:close()
        client = nil
    end

    pending = ""
end

--- Sends a newline acknowledgment to the backend. Returns `false` if disconnected or throws on send failure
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

-- Switches the TCP connection to non-blocking mode by setting its timeout to 0
function M.set_nonblocking()
    return client:settimeout(0)
end

return M
