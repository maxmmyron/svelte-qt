<script>
  import Greeting from './Greeting.svelte';
  let name = $state('Ada');
</script>

<Greeting {name} />
<button id="switch" onclick={() => name = name === 'Ada' ? 'Lin' : 'Ada'}>Switch</button>
