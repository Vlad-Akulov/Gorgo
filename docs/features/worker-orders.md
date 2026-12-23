# Workers take orders

Workers of both cities do nothing until told to.

- Pick Workers and right click a mine (Thebes), a Sawmill, a Farm or a building still going up. That is their job.
- They keep at it: if something moves them off, they walk back.
- A placed building goes up only while a builder is at it. Workers picked when you place it are sent there; otherwise
  right click the site with them. When it is done they wait for the next order.
- Any other move order, or Stop, ends the job. New Workers wait.
- There is no hauling: a Worker produces while standing at the job, and three is the most a mine, Sawmill or Farm uses.

On the server a Move onto a job is the order (`Sim::job_at`), so bots task their Workers the same way
(`Bot::task_workers`).
