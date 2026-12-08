/* gui/bridge/worker.h: one thread that runs jobs one at a time, in the
** order they were given, and is stopped before what they use goes.
** gui/bridge/CONTRACT.md */
#ifndef WORKER_H
# define WORKER_H

# include <QObject>
# include <QThread>

# include <functional>

class Worker
{
public:
	Worker();
	~Worker();
	void	run(std::function<void()> job);
	void	stop();

private:
	QThread	m_thread;
	QObject	m_context;
};

#endif
