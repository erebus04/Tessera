# Heating scheme

The buffer tank of your heating and the pipes around it, on a Tessera screen. Every part has the colour of its own
temperature sensor: blue is cold, yellow lukewarm, orange warm, red hot. The tank runs from the colour of its top sensor
to the colour of its bottom one, so you see at a glance how much of it is still warm.

- **A cell**: the temperature at the top of the tank, and the tank.
- **A block**: also its bottom temperature and the heat output.
- **Three cells wide or more, or the whole page**: the whole scheme. The supply and return of the heat source at the
  left, the tank cut open with the heating's coil and the corrugated coil for the tap water, and the floor heating and
  radiators at the right.

Nothing leaves your home: the tile reads sensors of Home Assistant and nothing else.

## Set up

1. In Tessera, open **Plugins**, choose **Add with a link** and paste `https://github.com/erebus04/Tessera`.
2. Add the plugin to a screen. The screen builds once.
3. In **Layout**, place the **Heating scheme** tile from the library's Plugins group.
4. In the tile's options, choose the sensor at the top of the buffer tank. Every other sensor is optional: what you
   leave empty is not drawn.

## Sensors

| Option | What it shows |
|---|---|
| Buffer tank, top | The large number, and the colour of the tank's top |
| Buffer tank, bottom | The colour of the tank's foot, and its value |
| Supply from and return to the heat source | The two pipes at the left |
| Heat output | Power in W or kW, between those pipes |
| Floor heating, supply and return | At the right; the return colours the lower pipe |
| Radiators, supply | At the right |
| Outside temperature | At the foot of the words, on a tile with the whole scheme |
