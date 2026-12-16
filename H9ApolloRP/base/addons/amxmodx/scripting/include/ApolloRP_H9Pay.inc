/*
 * ApolloRP_H9Pay.inc -- H9: the salary a job pays, set from outside (ARP_PayScale; docs\APOLLO_RP.txt, section 8; H9ApolloRP\ORIGIN.txt, item 49).
 *
 * ARP_Core pays each player the salary of his job as the core holds it (the job's row when it was read), and every screen that shows a salary (the HUD, /menu, the employment offer,
 * arp_joblist) reads the same number from the core. ARP_H9SetJobSalary changes that number in memory, so that the pay and the screens agree on what a plugin decides a job pays.
 * PAYDAY. With arp_h9_payday above 0 a payday comes every that many minutes. A job's salary is what one minute of work earns; ARP_Salary is called for each player once a minute and
 * a plugin that stops it keeps that minute's salary back. What was earned goes to the bank at the payday, or when the character leaves. With 0 (stock ARP) every ARP_Salary is a payday.
 * Only a plugin that includes this file declares the natives (ARP_PayScale does); ApolloRP.inc does not include it, so the other plugins of the set neither see it nor change with it.
 */

#if defined _ApolloRP_H9Pay_included
	#endinput
#endif

#define _ApolloRP_H9Pay_included

// Sets the salary the core holds for a job, in memory only: the job's row in the database is not changed, and the next map load reads the row again. Each player in the game
// who has the job is paid it from the next payday, and ARP_GetJobSalary, arp_joblist and every screen that shows a salary say it. Returns 1 when it is set.
// An ARP_Core that has no such native still loads a plugin that declares it, when the plugin has a native filter that lets the load go on (ARP_PayScale has one, and then pays by the
// ARP_Salary forward alone); such a plugin must not call it.
// jobid - the id of the job; salary - the amount, a whole number
native ARP_H9SetJobSalary(jobid,salary)

// Minutes from one payday to the next (arp_h9_payday); 0: stock ARP, which calls its 60 seconds "60m" and a salary of one payday "/hr"
native ARP_H9_PayMinutes()

// 1 while ARP_Salary is called for a payday, 0 while it is called for a minute of work before it
native ARP_H9_PaydayNow()

// Adds pay earned by work (ARP_H9PiecePay, docs\ARP_FACTORY_PAY.txt) to what the character is paid at the next payday: into his bank then, or when he leaves. With
// arp_h9_payday 0 it goes into the bank at once. Nothing on an adventure map or for a character that has not loaded. Returns what was added.
// Other plugins call ARP_H9AddEarned of ARP_H9PiecePay (include\ApolloRP_H9Piece.inc), which decides who is paid for what; not this.
native ARP_H9_AddEarned(id,amount)

// What the character has earned since the last payday, to be paid at the next: his salary's minutes and pay by work (0 with arp_h9_payday 0)
native ARP_H9_Earned(id)

// What a job's salary, and an amount that is paid once a payday, come to in an hour: the number for "/hr". Stock ARP's wording with arp_h9_payday 0.
stock ARP_H9_PerHour(salary,payday = 0)
{
	new minutes = ARP_H9_PayMinutes()

	return minutes ? salary * 60 + payday * 60 / minutes : salary + payday
}
