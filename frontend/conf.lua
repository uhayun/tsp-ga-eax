function love.conf(t)
    t.identity = "tsp-ga-eax"

    t.window.title = "TSP Solver and Visualizer (TSP-GA-EAX)"
    t.window.icon = "assets/images/window-icon/window_icon.png"

    t.version = "11.5"
    t.window.width = 1280
    t.window.height = 720
    t.window.resizable = true
    t.window.vsync = true

    t.modules.joystick = false
    t.modules.physics = false
    t.modules.audio = false
    t.modules.sound = false
    t.modules.video = false
end
