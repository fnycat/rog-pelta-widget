local bin = noctalia.pluginDir() .. "/peltad"

noctalia.runStream(bin, function(line)
    noctalia.state.set("pelta-battery-state", line)
end)