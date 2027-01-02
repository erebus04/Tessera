# Heating scheme

The buffer tank of your heating and the pipes around it, on a Tessera screen. Every part has the colour of its own
temperature sensor: blue is cold, yellow lukewarm, orange warm, red hot. The tank runs from the colour of its top sensor
to the colour of its bottom one, so you see at a glance how much of it is still warm.

- **A cell**: the temperature at the top of the tank, and the tank.
- **A block**: also its bottom temperature and the heat output.
- **Three cells wide or more**: the scheme. The tank cut open, with the heating's coil, the corrugated coil for the tap
  water and its two temperatures written in it; the supply and return of the heat source at the left; the floor heating,
  radiators, return and outside temperature as a list at the right.
- **As wide as the page**: the house is drawn too. The supply and return headers, a circuit for the radiators and one for
  the floor heating with their pumps, and the tap water with the pump that circulates it. A pump is green while it runs.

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
| Buffer tank, top | The colour of the tank's top, and its value: large on a small tile, in the tank's head on the scheme |
| Buffer tank, bottom | The colour of the tank's foot, and its value |
| Supply from and return to the heat source | The two pipes at the left |
| Heat output | Power in W or kW, between those pipes |
| Floor heating, supply and return | At the right; the return colours the lower pipe |
| Radiators, supply | At the right |
| Outside temperature | In the list at the right, or at the top right of a tile as wide as the page |
| Pumps: radiators, floor heating, circulation | On a tile as wide as the page: the pump in its circuit, green while it runs |
