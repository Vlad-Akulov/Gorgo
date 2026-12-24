# Workers take orders

Workers of both cities do nothing until told to.

- Pick Workers and right click a mine (Thebes), a Sawmill, a Farm or a building still going up. That is their job.
- They keep at it: if something moves them off, they walk back.
- A placed building goes up only while a builder is at it. Workers picked when you place it are sent there; otherwise
  right click the site with them. When it is done they wait for the next order.
- Any other move order, or Stop, ends the job. New Workers wait.
- **.** or the Idle button goes round Workers with no job and Traders with no route.
- Shift (placing a building, or right clicking one) queues up to four jobs behind the site a builder is raising.
- There is no hauling: a Worker produces while standing at the job, and three is the most a mine, Sawmill or Farm uses.
- A full one takes no more, however they are sent: a Worker it has no room for carries on with what it had, and a
  line says "Sawmill is full (3/3)". Workers still walking there count; a dead one gives up the place. A group sends only
  as many as there is room for (Workers with no job first, then the nearest), so pick all your Workers and click each job
  in turn. Click a mine, Sawmill or Farm to see its count. Building sites take any number.

On the server a Move onto a job is the order (`Sim::job_at`), so bots task their Workers the same way
(`Bot::task_workers`).
