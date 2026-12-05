============================== DO NEXT ==============================

1. Object selection and deletion

Select individual objects or groups, clearly show the selection, and delete them as one undoable action.

- [x] Assign unique entity IDs. DONE 
- [x] Add a separate Select mode. DONE 
- [x] Click to select one object. DONE 
- [x] Shift + click to add or remove an object from selection. DONE 
- [x] Drag a selection box to select several objects. DONE 
- [x] Highlight selected objects. DONE 
- [x] Delete all selected objects with Delete. DONE 
- [x] Restore the whole deletion with Ctrl + Z and redo it with Ctrl + Y. DONE 
- [x] Ignore shortcuts while typing in UI fields. DONE 
- [x] Clear selection when creating or loading a scene. DONE 

First milestone: select two objects, delete them together, and restore both with one undo. DONE 

2. Editor undo/redo

Extend the existing terrain history so object edits can also be undone and redone consistently. - DONE 

- [x] Extend history beyond terrain changes.  DONE 
- [x] Undo and redo object placement, deletion, and property changes.  DONE 
- [x] Treat each drag or batch operation as one action.  DONE 
- [x] First milestone: place an object, undo its placement, and redo it successfully. - DONE

============================== ENGINE FOUNDATION ==============================

3. Terrain autotiling with manual mask assignment
	Keep the existing editor and painting tools. Assign neighbour masks to tiles directly on a spritesheet so painting terrain automatically selects the correct edges and corners.
	- [ ] Create named autotile sets, such as Grass, Dirt, and Water.
	- [ ] Select tiles on the spritesheet without exporting separate images.
	- [ ] Add a clickable 3x3 neighbour grid for assigning each tile's mask.
	- [ ] Save and load the mapping: autotile set + mask -> spritesheet rectangle.
	- [ ] Show which of the 47 valid masks are assigned or missing.
	- [ ] Allow selecting an autotile set for painting.
	- [ ] Store the terrain set on each map cell.
	- [ ] Calculate each cell's mask from neighbours belonging to the same set.
	- [ ] Count diagonals only when both adjoining straight neighbours connect.
	- [ ] Automatically update the painted or erased cell and its eight neighbours.
	- [ ] Use a default tile when a mask has not been assigned.
	- [ ] Make autotiling work with brush, rectangle, bucket, undo, redo, and scene loading.
	Neighbour bit values:
	  1    2    4
	  8    .   16
	 32   64  128
	First milestone: assign a few masks to one terrain set, paint it, and confirm that tiles change correctly when neighbours are added or removed.


3. Entity properties and lifecycle

Give entities the data and shared lifecycle functions needed by both the editor and the running game.

- [ ] Store world position separately from grid placement.
- [ ] Spawn and destroy entities through shared functions.
- [ ] Add entity tags or flags: player, enemy, pickup, and solid.
- [ ] Expose editable properties in the inspector.
- [ ] Save and load the new entity data.
- [ ] Add components as concrete features need them.

First milestone: edit an entity's world position and tags, then save and reload them correctly.

4. Runtime and game states

Build on the existing Application, Game, update/render loop, and delta time to support play states without changing the editable scene.

- [ ] Add playing, paused, and menu states.
- [ ] Keep runtime changes separate from the editable scene.
- [ ] Restore the editor scene when stopping play.

First milestone: enter play, move an entity, pause, and stop with the original editor scene intact.

5. Game input system

Define gameplay actions independently of editor controls so game bindings and input states can be managed in one place.

- [ ] Separate game input from editor input.
- [ ] Define actions: Move, Jump, Attack, and Interact.
- [ ] Support configurable key bindings.
- [ ] Track pressed, held, and released states.
- [ ] Handle window focus and paused input.

First milestone: bind a movement action and confirm its pressed, held, and released states without triggering editor controls.

============================== FIRST PLAYABLE SCENE ==============================

6. Player/character

Add a player that spawns in the scene and moves through the game input system using world coordinates.

- [ ] Create a player entity and sprite.
- [ ] Implement movement using world coordinates and delta time.
- [ ] Support WASD or arrow keys through the input system.
- [ ] Add player spawning and position tracking.

First milestone: start play and move a visible player at a consistent speed across different frame rates.

7. Physics/collision - Box2D

Use Box2D to give entities physical bodies, collision responses, and triggers suited to the chosen movement style.

- [ ] Choose top-down or platformer movement first.
- [ ] Integrate Box2D with a fixed physics timestep.
- [ ] Support static, dynamic, and kinematic bodies.
- [ ] Add box colliders and collision response.
- [ ] Configure collision categories, masks, and groups.
- [ ] Add sensors, triggers, and collision events.
- [ ] Synchronize physics transforms with entities.
- [ ] Add collider editing and debug outlines.
- [ ] Save and load collider settings.

First milestone: move a dynamic body into a static wall and confirm that collision prevents it passing through.

8. Camera follow

Keep the player in view with smooth camera movement and limits at the edges of the level.

- [ ] Follow the player.
- [ ] Smooth camera movement.
- [ ] Add camera bounds or limits.

First milestone: follow the moving player without showing space beyond the configured level bounds.

9. Sprite animation

Play sprite frames over time and switch animations when the character's state changes.

- [ ] Define animation frames and timing.
- [ ] Support looping and one-shot playback.
- [ ] Add idle, walk, and attack states.
- [ ] Add an animation controller and transitions.
- [ ] Save and load animation definitions.

First milestone: switch a character between looping idle and walk animations as movement starts and stops.

10. Audio - use a library

Use an audio library to manage sound effects, background music, playback controls, and volume.

- [ ] Add an audio manager.
- [ ] Play sound effects.
- [ ] Play background music.
- [ ] Add master, music, and effects volume controls.
- [ ] Support pause, stop, and resource cleanup.

First milestone: play background music and a triggered sound effect with independently adjustable volumes.

============================== GAME-SPECIFIC SYSTEMS ==============================

11. Entity behaviour

Add gameplay behaviours through the entity/component lifecycle, with editable settings for each entity.

- [ ] Add an entity/component update lifecycle.
- [ ] Implement interactions for pickups, doors, and switches.
- [ ] Add enemy movement and AI.
- [ ] Add health and damage.
- [ ] Expose properties such as speed and attack damage.

First milestone: interact with a pickup or switch and observe its behaviour update the scene.

12. Game rules and progression

Define how a level is completed or failed and how the player moves through the game.

- [ ] Add win and lose conditions.
- [ ] Track scoring.
- [ ] Implement level transitions.
- [ ] Add progression and checkpoints.
- [ ] Add save-game data if needed.

First milestone: complete a level objective and transition to the next level.
