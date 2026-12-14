<script>
  let todos = $state([]);
  let draft = $state('');
  let filter = $state('all');
  let editingId = $state(null);
  let editText = $state('');
  let nextId = 1;

  let remaining = $derived(todos.filter((todo) => !todo.done).length);
  let visibleTodos = $derived(todos.filter((todo) =>
    filter === 'all' || (filter === 'completed' ? todo.done : !todo.done)
  ));

  function addTodo() {
    const title = draft.trim();
    if (!title) return;
    todos = [...todos, { id: nextId++, title, done: false }];
    draft = '';
    if (filter === 'completed') filter = 'all';
  }

  function setDone(id, done) {
    todos = todos.map((todo) => todo.id === id ? { ...todo, done } : todo);
  }

  function editTodo(todo) {
    editingId = todo.id;
    editText = todo.title;
  }

  function saveEdit(id) {
    const title = editText.trim();
    if (!title) return;
    todos = todos.map((todo) => todo.id === id ? { ...todo, title } : todo);
    editingId = null;
  }

  function removeTodo(id) {
    todos = todos.filter((todo) => todo.id !== id);
    if (editingId === id) editingId = null;
  }

  function clearCompleted() {
    if (todos.some((todo) => todo.id === editingId && todo.done)) editingId = null;
    todos = todos.filter((todo) => !todo.done);
  }
</script>

<main align="top-left" gap={14}>
  <header gap={2}>
    <h1>Todo List</h1>
    <p class="muted">{remaining} of {todos.length} remaining</p>
  </header>

  <div direction="row" gap={8}>
    <input
      type="text"
      aria-label="New task"
      placeholder="Get it done"
      value={draft}
      oninput={(e) => draft = e.target.value}
      onkeydown={(event) => {
        if (event.key !== 'Enter') return;
        event.preventDefault();
        if (!event.repeat) addTodo();
      }}
    />
    <button class="primary" disabled={!draft.trim()} onclick={addTodo}>Add</button>
  </div>

  <section aria-label="Tasks" gap={6}>
    {#each visibleTodos as todo (todo.id)}
      <div class="task" direction="row" gap={8}>
        <input
          type="checkbox"
          aria-label={todo.done ? `Mark ${todo.title} active` : `Complete ${todo.title}`}
          checked={todo.done}
          onchange={(event) => setDone(todo.id, event.target.checked)}
        />
        {#if editingId === todo.id}
          <input type="text" aria-label="Edit task" value={editText} oninput={(event) => editText = event.target.value} />
          <button class="primary" disabled={!editText.trim()} onclick={() => saveEdit(todo.id)}>Save</button>
          <button onclick={() => editingId = null}>Cancel</button>
        {:else}
          <p class:muted={todo.done}>{todo.title}</p>
          <button onclick={() => editTodo(todo)}>Edit</button>
          <button class="remove" aria-label={`Remove ${todo.title}`} onclick={() => removeTodo(todo.id)}>Remove</button>
        {/if}
      </div>
    {:else}
      <p class="empty">{todos.length === 0 ? 'No tasks yet. Add one above.' : 'No tasks match this filter.'}</p>
    {/each}
  </section>
</main>

<style>
  h1 {
    color: #26233f;
    font-size: 30px;
    font-weight: 700;
  }

  p { color: #302d48; }
  .muted, .empty { color: #625f74; }

  .empty, .task {
    background-color: #f5f3fa;
    border-radius: 8px;
    padding: 8px;
  }

  input[type="text"], select, button {
    border: 1px solid #d9d5e6;
    border-radius: 6px;
    padding: 7px 10px;
  }

  input[type="text"], select {
    background-color: white;
    color: #26233f;
  }

  button {
    background-color: #eeebf6;
    color: #38334f;
  }

  button:hover { background-color: #e2deef; }
  .primary { background-color: #5441a8; color: white; }
  .primary:hover { background-color: #47358f; }
  .remove { color: #8d3650; }
</style>
