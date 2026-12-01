noctalia.setUpdateInterval(5000)

local frames = { "⠋", "⠙", "⠹", "⠸", "⠼", "⠴", "⠦", "⠧", "⠇", "⠏" }
local frame = 0
local loading = true

noctalia.state.watch("pelta-battery-state", function(b)
    loading = false

    if b == "Disconnected" then
        barWidget.setGlyph("battery-off")
        barWidget.setText("Disconnected")
    else
        local charge = tonumber(b:sub(1, -2))

        local glyph
        if charge < 10 then
            barWidget.setGlyphColor("error")
        else
            barWidget.setGlyphColor("on_surface")
        end

        if charge < 25 then
            glyph = "battery-1"
        elseif charge < 50 then
            glyph = "battery-2"
        elseif charge < 75 then
            glyph = "battery-3"
        else
            glyph = "battery-4"
        end

        barWidget.setGlyph(glyph)
        barWidget.setText(b)
    end
end)

barWidget.setTooltip("ASUS ROG PELTA battery level")
barWidget.setGlyph("battery-off")

function update()
    if loading then
        noctalia.setUpdateInterval(100)
        frame = frame % #frames + 1
        barWidget.setText(frames[frame])
    else
        noctalia.setUpdateInterval(5000)
    end
end