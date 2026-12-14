<script>
  let items = $state(['One', 'Two']);
</script>

<button id="reverse" onclick={() => items = [...items].reverse()}>Reverse</button>
<section id="items" direction="row">
  {#each items as item (item)}
    <span id={item}>{item}</span>
  {/each}
</section>
