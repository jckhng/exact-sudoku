import { useEffect, useMemo, useState } from "react";

const SIZE = 9;
const BOX = 3;
const DIGITS = [1, 2, 3, 4, 5, 6, 7, 8, 9] as const;
type Digit = 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9;
type Cell = 0 | Digit;
type Grid = Cell[][];
type Notes = boolean[][][];
type Difficulty = "easy" | "medium" | "hard";

interface Snapshot {
  grid: Grid;
  notes: Notes;
}

interface GameState extends Snapshot {
  puzzle: Grid;
  solution: Grid;
  fixed: boolean[][];
  history: Snapshot[];
  difficulty: Difficulty;
}

interface PersistedState {
  game: GameState;
  savedGame: GameState | null;
  selected: [number, number];
  noteMode: boolean;
}

const STORAGE_KEY = "exact-sudoku-pwa-v1";
const BLANKS: Record<Difficulty, number> = { easy: 36, medium: 46, hard: 54 };

function emptyGrid(): Grid {
  return Array.from({ length: SIZE }, () => Array<Cell>(SIZE).fill(0));
}

function emptyNotes(): Notes {
  return Array.from({ length: SIZE }, () => Array.from({ length: SIZE }, () => Array<boolean>(10).fill(false)));
}

function cloneGrid(grid: Grid): Grid {
  return grid.map((row) => [...row] as Cell[]);
}

function cloneNotes(notes: Notes): Notes {
  return notes.map((row) => row.map((cell) => [...cell]));
}

function shuffle<T>(items: T[]): T[] {
  const a = [...items];
  for (let i = a.length - 1; i > 0; i--) {
    const j = Math.floor(Math.random() * (i + 1));
    [a[i], a[j]] = [a[j], a[i]];
  }
  return a;
}

function pattern(row: number, col: number): number {
  return (BOX * (row % BOX) + Math.floor(row / BOX) + col) % SIZE;
}

function generateSolution(): Grid {
  const rows = shuffle([0, 1, 2]).flatMap((band) => shuffle([0, 1, 2]).map((row) => band * BOX + row));
  const cols = shuffle([0, 1, 2]).flatMap((stack) => shuffle([0, 1, 2]).map((col) => stack * BOX + col));
  const nums = shuffle([...DIGITS]) as Digit[];
  return rows.map((row) => cols.map((col) => nums[pattern(row, col)]));
}

function makePuzzle(solution: Grid, difficulty: Difficulty): Grid {
  const puzzle = cloneGrid(solution);
  const cells = shuffle(Array.from({ length: SIZE * SIZE }, (_, i) => i));
  for (const idx of cells.slice(0, BLANKS[difficulty])) {
    puzzle[Math.floor(idx / SIZE)][idx % SIZE] = 0;
  }
  return puzzle;
}

function newGame(difficulty: Difficulty): GameState {
  const solution = generateSolution();
  const puzzle = makePuzzle(solution, difficulty);
  const fixed = puzzle.map((row) => row.map((value) => value !== 0));
  const notes = emptyNotes();
  return {
    puzzle,
    solution,
    fixed,
    grid: cloneGrid(puzzle),
    notes,
    history: [{ grid: cloneGrid(puzzle), notes: cloneNotes(notes) }],
    difficulty
  };
}

function isComplete(game: GameState): boolean {
  for (let row = 0; row < SIZE; row++)
    for (let col = 0; col < SIZE; col++)
      if (game.grid[row][col] !== game.solution[row][col]) return false;
  return true;
}

function hasMistake(game: GameState, row: number, col: number): boolean {
  return game.grid[row][col] !== 0 && game.grid[row][col] !== game.solution[row][col];
}

function conflicts(grid: Grid, row: number, col: number, value: Cell): boolean {
  if (value === 0) return false;
  for (let i = 0; i < SIZE; i++) {
    if (i !== col && grid[row][i] === value) return true;
    if (i !== row && grid[i][col] === value) return true;
  }
  const br = Math.floor(row / BOX) * BOX;
  const bc = Math.floor(col / BOX) * BOX;
  for (let y = br; y < br + BOX; y++)
    for (let x = bc; x < bc + BOX; x++)
      if ((y !== row || x !== col) && grid[y][x] === value) return true;
  return false;
}

function pushSnapshot(game: GameState, grid: Grid, notes: Notes): GameState {
  return { ...game, grid, notes, history: [...game.history, { grid: cloneGrid(grid), notes: cloneNotes(notes) }] };
}

function placeValue(game: GameState, row: number, col: number, value: Cell, noteMode: boolean): GameState {
  if (game.fixed[row][col]) return game;
  const grid = cloneGrid(game.grid);
  const notes = cloneNotes(game.notes);
  if (noteMode && value !== 0) {
    notes[row][col][value] = !notes[row][col][value];
  } else {
    grid[row][col] = value;
    notes[row][col] = Array<boolean>(10).fill(false);
    if (value !== 0) {
      for (let i = 0; i < SIZE; i++) {
        notes[row][i][value] = false;
        notes[i][col][value] = false;
      }
      const br = Math.floor(row / BOX) * BOX;
      const bc = Math.floor(col / BOX) * BOX;
      for (let y = br; y < br + BOX; y++)
        for (let x = bc; x < bc + BOX; x++)
          notes[y][x][value] = false;
    }
  }
  return pushSnapshot(game, grid, notes);
}

function undo(game: GameState): GameState {
  if (game.history.length <= 1) return game;
  const history = game.history.slice(0, -1);
  const snap = history[history.length - 1];
  return { ...game, grid: cloneGrid(snap.grid), notes: cloneNotes(snap.notes), history };
}

function loadState(): PersistedState {
  const fallback: PersistedState = { game: newGame("medium"), savedGame: null, selected: [0, 0], noteMode: false };
  try {
    const raw = localStorage.getItem(STORAGE_KEY);
    return raw ? { ...fallback, ...JSON.parse(raw) } : fallback;
  } catch {
    return fallback;
  }
}

function clueCount(game: GameState): number {
  return game.puzzle.flat().filter(Boolean).length;
}

export default function App() {
  const initial = useMemo(loadState, []);
  const [game, setGame] = useState<GameState>(initial.game);
  const [savedGame, setSavedGame] = useState<GameState | null>(initial.savedGame);
  const [selected, setSelected] = useState<[number, number]>(initial.selected);
  const [noteMode, setNoteMode] = useState(initial.noteMode);
  const [message, setMessage] = useState("Select a square, then enter a number.");
  const [showNotes, setShowNotes] = useState(true);

  const [selRow, selCol] = selected;
  const selectedValue = game.grid[selRow][selCol];
  const done = isComplete(game);

  useEffect(() => {
    localStorage.setItem(STORAGE_KEY, JSON.stringify({ game, savedGame, selected, noteMode }));
  }, [game, savedGame, selected, noteMode]);

  function start(difficulty = game.difficulty) {
    const next = newGame(difficulty);
    setGame(next);
    setSelected([0, 0]);
    setMessage(`${difficulty[0].toUpperCase()}${difficulty.slice(1)} puzzle. ${clueCount(next)} clues.`);
  }

  function enter(value: Cell) {
    if (done) return;
    if (game.fixed[selRow][selCol]) {
      setMessage("That square is part of the puzzle.");
      return;
    }
    const next = placeValue(game, selRow, selCol, value, noteMode);
    setGame(next);
    if (value === 0) setMessage("Square cleared.");
    else if (!noteMode && value === game.solution[selRow][selCol]) setMessage("Correct.");
    else if (!noteMode) setMessage("That does not match the solution.");
    else setMessage(`Note ${value} toggled.`);
  }

  function hint() {
    if (done || game.fixed[selRow][selCol]) return;
    const next = placeValue(game, selRow, selCol, game.solution[selRow][selCol], false);
    setGame(next);
    setMessage("Hint filled.");
  }

  function check() {
    let mistakes = 0;
    let empty = 0;
    for (let row = 0; row < SIZE; row++)
      for (let col = 0; col < SIZE; col++) {
        if (game.grid[row][col] === 0) empty++;
        else if (hasMistake(game, row, col)) mistakes++;
      }
    if (mistakes) setMessage(`${mistakes} mistake${mistakes === 1 ? "" : "s"} found.`);
    else if (empty) setMessage(`No mistakes. ${empty} squares left.`);
    else setMessage("Puzzle complete.");
  }

  return (
    <main className="app">
      <header className="hero">
        <h1>Exact Sudoku</h1>
        <p>{done ? "Puzzle complete." : message}</p>
      </header>

      <section className="toolbar" aria-label="Actions">
        <button onClick={() => start()}>New</button>
        <button onClick={() => setGame(undo(game))} disabled={game.history.length <= 1}>Undo</button>
        <button onClick={hint} disabled={done || game.fixed[selRow][selCol]}>Hint</button>
        <button onClick={check}>Check</button>
        <button onClick={() => { setSavedGame(game); setMessage("Game saved."); }}>Save</button>
        <button onClick={() => { if (savedGame) { setGame(savedGame); setMessage("Saved game loaded."); } }} disabled={!savedGame}>Load</button>
      </section>

      <section className="settings" aria-label="Settings">
        <label>
          Difficulty
          <select value={game.difficulty} onChange={(e) => start(e.target.value as Difficulty)}>
            <option value="easy">Easy</option>
            <option value="medium">Medium</option>
            <option value="hard">Hard</option>
          </select>
        </label>
        <label className="toggle">
          <input type="checkbox" checked={noteMode} onChange={(e) => setNoteMode(e.target.checked)} />
          Notes mode
        </label>
        <label className="toggle">
          <input type="checkbox" checked={showNotes} onChange={(e) => setShowNotes(e.target.checked)} />
          Show notes
        </label>
      </section>

      <section className="play-area">
        <div className="board sudoku-board" aria-label="Sudoku board">
          {game.grid.map((row, y) =>
            row.map((value, x) => {
              const same = selectedValue !== 0 && value === selectedValue;
              const selectedCell = y === selRow && x === selCol;
              const conflict = conflicts(game.grid, y, x, value);
              const mistake = hasMistake(game, y, x);
              return (
                <button
                  key={`${y}-${x}`}
                  className={`cell ${selectedCell ? "selected" : ""} ${same ? "same" : ""} ${game.fixed[y][x] ? "fixed" : ""} ${conflict ? "conflict" : ""} ${mistake ? "mistake" : ""}`}
                  onClick={() => setSelected([y, x])}
                >
                  {value !== 0 ? (
                    <span>{value}</span>
                  ) : showNotes ? (
                    <span className="notes-grid">
                      {DIGITS.map((digit) => <i key={digit}>{game.notes[y][x][digit] ? digit : ""}</i>)}
                    </span>
                  ) : null}
                </button>
              );
            })
          )}
        </div>

        <aside className="side-panel">
          <div className="status-card">
            <h2>Status</h2>
            <p>Clues: {clueCount(game)}</p>
            <p>Moves: {Math.max(0, game.history.length - 1)}</p>
            <p>Selected: R{selRow + 1} C{selCol + 1}</p>
          </div>
          <div className="keypad" aria-label="Number pad">
            {DIGITS.map((digit) => <button key={digit} onClick={() => enter(digit)}>{digit}</button>)}
            <button className="wide" onClick={() => enter(0)}>Clear</button>
          </div>
        </aside>
      </section>
    </main>
  );
}
